#!/usr/bin/env python3
"""Summarize GCC gcov JSON records from a dedicated instrumented build.

Lines are merged by source path and line number. Branches are counted per
translation-unit record (not deduplicated across template instances). Compiled
but unexecuted objects contribute zero counts. Uncompiled code is not measured.
"""
import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import gzip
from html import escape
import json
from pathlib import Path
from urllib.parse import quote
import subprocess
import tempfile


PROJECTS = {
    'lo6rs': ('include/lo6rs/', 'src/', 'examples/'),
    'ilcpl': ('embedded/ilcpl/include/ilcpl/', 'embedded/ilcpl/src/', 'embedded/ilcpl/examples/'),
}


def hit_total(hit, total):
    return {'hit': hit, 'total': total}


BRANCH_METRICS = ('branch_records', 'non_throw_branch_records',
                  'throw_branch_records', 'unclassified_branch_records')


def branch_counts(branches):
    """Exclude only explicit gcov throw edges; retain unclassified records."""
    groups = (branches, [b for b in branches if b.get('throw') is not True],
              [b for b in branches if b.get('throw') is True],
              [b for b in branches if not isinstance(b.get('throw'), bool)])
    return {key: hit_total(sum(b['count'] > 0 for b in group), len(group))
            for key, group in zip(BRANCH_METRICS, groups)}


def add_counts(target, counts):
    for key in ('hit', 'total'):
        target[key] += counts[key]


def read_object_report(gcov, notes):
    """Read one gcov notes file in its own directory (basenames may collide)."""
    data_exists = notes.with_suffix('.gcda').is_file()
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        subprocess.run([gcov, '-j', '-b', '-c', str(notes)], cwd=work,
                       check=True, stdout=subprocess.DEVNULL)
        reports = sorted(work.glob('*.gcov.json.gz'))
        if not reports:
            raise RuntimeError(f'gcov produced no JSON for {notes}')
        documents = []
        for report in reports:
            with gzip.open(report, 'rt') as stream:
                documents.append(json.load(stream))
        return data_exists, documents


def object_reports(gcov, notes, jobs):
    """Bound outstanding reports; merge in sorted input order even when concurrent."""
    if jobs < 1:
        raise ValueError('coverage jobs must be positive')
    if jobs == 1:
        for path in notes:
            yield read_object_report(gcov, path)
        return
    remaining = iter(notes)
    with ThreadPoolExecutor(max_workers=jobs) as executor:
        pending = deque()
        for _ in range(jobs):
            path = next(remaining, None)
            if path is None:
                break
            pending.append(executor.submit(read_object_report, gcov, path))
        while pending:
            yield pending.popleft().result()
            path = next(remaining, None)
            if path is not None:
                pending.append(executor.submit(read_object_report, gcov, path))


def collect(root, build, gcov, projects, jobs=1):
    root = root.resolve()
    build = build.resolve()
    stats = {project: {'files': {}, 'object_reports': 0,
                       'executed_object_reports': 0} for project in projects}
    for data_exists, documents in object_reports(gcov, sorted(build.rglob('*.gcno')), jobs):
        for document in documents:
            directory = Path(document['current_working_directory'])
            seen = set()
            for source in document['files']:
                path = (directory / source['file']).resolve()
                if not path.is_relative_to(root):
                    continue
                name = path.relative_to(root).as_posix()
                project = next((p for p in projects if name.startswith(PROJECTS[p])), None)
                if project is None or not source['lines']:
                    continue
                seen.add(project)
                entry = stats[project]['files'].setdefault(name, {
                    'lines': {}, 'line_branches': {}, 'line_non_throw_branches': {},
                    **{key: hit_total(0, 0) for key in BRANCH_METRICS},
                })
                for line in source['lines']:
                    n = line['line_number']
                    entry['lines'][n] = entry['lines'].get(n, False) or line['count'] > 0
                    branches = line.get('branches', [])
                    if not branches:
                        continue
                    counts = branch_counts(branches)
                    for key, count in counts.items():
                        add_counts(entry[key], count)
                    for metric, key in (('branch_records', 'line_branches'),
                                        ('non_throw_branch_records', 'line_non_throw_branches')):
                        if counts[metric]['total']:
                            add_counts(entry[key].setdefault(n, hit_total(0, 0)), counts[metric])
            for project in seen:
                stats[project]['object_reports'] += 1
                stats[project]['executed_object_reports'] += int(data_exists)
    result = {}
    for project, stat in stats.items():
        files = {}
        for name, entry in sorted(stat['files'].items()):
            counts = entry['lines']
            files[name] = {**hit_total(sum(counts.values()), len(counts)),
                           'uncovered_lines': sorted(n for n, hit in counts.items() if not hit),
                           'covered_lines': sorted(n for n, hit in counts.items() if hit),
                           'line_branches': dict(sorted(entry['line_branches'].items())),
                           'line_non_throw_branches': dict(sorted(entry['line_non_throw_branches'].items())),
                           **{key: entry[key] for key in BRANCH_METRICS}}
        lines = hit_total(sum(x['hit'] for x in files.values()), sum(x['total'] for x in files.values()))
        if not lines['total'] or not lines['hit'] or not stat['executed_object_reports']:
            raise RuntimeError(f'no executed {project.upper()} coverage data; build and execute instrumented tests first')
        result[project] = {
            'object_reports': stat['object_reports'],
            'executed_object_reports': stat['executed_object_reports'],
            'lines': lines,
            **{key: hit_total(sum(x[key]['hit'] for x in files.values()),
                              sum(x[key]['total'] for x in files.values())) for key in BRANCH_METRICS},
            'files': files,
        }
    return result


def summarize(root, build, gcov):
    """Preserve the original single-project report interface."""
    return collect(root, build, gcov, ('lo6rs',))['lo6rs']


def fraction(counts):
    hit, total = counts['hit'], counts['total']
    return f'{hit:,}/{total:,} ({100 * hit / total:.2f}%)' if total else '0/0 (n/a)'


def markdown(reports):
    rows = ['## C++ code coverage (GCC Debug)', '',
            '| Project | Source lines hit | Branch records taken | Non-throw records taken |',
            '| --- | ---: | ---: | ---: |']
    for project, report in reports.items():
        rows.append(f"| {project.upper()} | {fraction(report['lines'])} | {fraction(report['branch_records'])} | {fraction(report['non_throw_branch_records'])} |")
    rows += ['', 'Lines are merged across translation units; branches are per-record, including template instances.',
             'Non-throw counts exclude only explicit gcov throw edges; unclassified records remain included.',
             'Neither branch measure is source-level decision coverage.',
             'Compiled objects without execution data count as uncovered. Uncompiled code is not measured.',
             'Library headers, adapter sources and examples are included; test and external sources are excluded.', '']
    return '\n'.join(rows)



HTML_STYLE = """
:root { color-scheme: light dark; font: 16px system-ui, sans-serif; }
body { margin: 1.5rem; }
a { color: #175bb4; } a:visited { color: #7145a5; }
table { border-collapse: collapse; width: 100%; }
th, td { padding: .4rem .65rem; text-align: left; border-bottom: 1px solid #8886; }
th { background: #8882; }
.source { width: max-content; min-width: 100%; font: .9rem ui-monospace, monospace; }
.source td { padding: .12rem .55rem; border: 0; vertical-align: top; }
.source th { font: .9rem system-ui, sans-serif; }
.source td.code { white-space: pre; tab-size: 4; width: 100%; }
.source td.number, .source td.state, .source td.branches { white-space: nowrap; }
.source td.number { text-align: right; }
.covered { background: #d9f2df; color: #173f21; }
.uncovered { background: #ffe0e0; color: #741e22; }
.unmeasured { background: transparent; }
.partial { font-weight: bold; text-decoration: underline dotted; }
tr:target { outline: 2px solid #b57500; outline-offset: -2px; }
.legend span { display: inline-block; padding: .2rem .5rem; margin-right: .5rem; }
.scroll { overflow-x: auto; }
@media (prefers-color-scheme: dark) {
  a { color: #9ac6ff; } a:visited { color: #d2b0ff; }
  .covered { background: #183c28; color: #b7e9c0; }
  .uncovered { background: #512529; color: #ffd0d0; }
}
"""

HTML_NOTE = ('Lines are merged across translation units; branch records are not deduplicated '
             'across template instantiations. Non-throw counts exclude only explicit gcov throw edges; '
             'unclassified records remain included. Neither metric is source-level decision coverage. '
             'Uncompiled code is not measured.')


def html_page(path, title, body, stylesheet):
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(
        '<!doctype html>\n<html lang="en"><head><meta charset="utf-8">'
        '<meta name="viewport" content="width=device-width, initial-scale=1">'
        f'<title>{escape(title)}</title><link rel="stylesheet" href="{stylesheet}">'
        f'</head><body><h1>{escape(title)}</h1>{body}</body></html>\n', encoding='utf-8')


def source_html(root, project_dir, name, entry):
    """Render every physical source line, including lines not measured by gcov."""
    source = (root / name).resolve()
    if not source.is_relative_to(root):
        raise RuntimeError(f'coverage source outside repository: {name}')
    # Keep physical line numbering (str.splitlines also splits form feeds).
    lines = source.read_text(encoding='utf-8', errors='replace').split('\n')
    if lines[-1] == '':
        lines.pop()
    covered, uncovered = set(entry['covered_lines']), set(entry['uncovered_lines'])
    measured = covered | uncovered
    if any(n < 1 or n > len(lines) for n in measured):
        raise RuntimeError(f'coverage source line outside current file: {name}')
    path = project_dir / 'source' / (name + '.html')
    up = '../' * len(path.parent.relative_to(project_dir).parts)
    body = [f'<p><a href="{up}index.html">Project index</a> | '
            f'<a href="{up}../index.html">All projects</a></p>',
            f'<p>Lines: {fraction(entry)} | Branch records: {fraction(entry["branch_records"])} | Non-throw records: {fraction(entry["non_throw_branch_records"])}</p>',
            '<p class="legend"><span class="covered">Covered</span>'
            '<span class="uncovered">Uncovered</span><span>Not measured</span> '
            'Underlined raw counts indicate partial coverage; underlined non-throw counts indicate incomplete coverage.</p>']
    if uncovered:
        body.append(f'<p><a href="#L{min(uncovered)}">First uncovered line</a></p>')
    incomplete = [n for n, counts in entry['line_non_throw_branches'].items()
                  if counts['hit'] < counts['total']]
    if incomplete:
        body.append(f'<p><a href="#L{min(incomplete)}">First incomplete non-throw branch line</a></p>')
    body.append('<div class="scroll"><table class="source"><thead><tr>'
                '<th scope="col">Line</th><th scope="col">Status</th>'
                '<th scope="col">Branches taken</th><th scope="col">Non-throw branches</th><th scope="col">Source</th>'
                '</tr></thead><tbody>')
    for number, line in enumerate(lines, 1):
        state = 'covered' if number in covered else 'uncovered' if number in uncovered else 'unmeasured'
        status = {'covered': 'Hit', 'uncovered': 'Miss', 'unmeasured': '—'}[state]
        branches = entry['line_branches'].get(number)
        branch_text = fraction(branches) if branches else '—'
        partial = ' partial' if branches and 0 < branches['hit'] < branches['total'] else ''
        filtered = entry['line_non_throw_branches'].get(number)
        filtered_text = fraction(filtered) if filtered else '—'
        incomplete_class = ' partial' if filtered and filtered['hit'] < filtered['total'] else ''
        body.append(f'<tr id="L{number}" class="{state}"><td class="number">'
                    f'<a href="#L{number}">{number}</a></td><td class="state">{status}</td>'
                    f'<td class="branches{partial}">{branch_text}</td>'
                    f'<td class="branches{incomplete_class}">{filtered_text}</td>'
                    f'<td class="code">{escape(line)}</td></tr>')
    body.append('</tbody></table></div>')
    html_page(path, name, '\n'.join(body), up + '../style.css')


def write_html(root, output, reports):
    """Write a portable, dependency-free HTML tree from the same report data."""
    root = root.resolve()
    output.mkdir(parents=True, exist_ok=True)
    (output / 'style.css').write_text(HTML_STYLE, encoding='utf-8')
    table_header = '<table><thead><tr><th scope="col">Name</th><th scope="col">Lines hit</th>' \
                   '<th scope="col">Branch records taken</th><th scope="col">Non-throw records taken</th></tr></thead><tbody>'
    rows = [table_header]
    for project, report in reports.items():
        project_dir = output / project
        rows.append(f'<tr><td><a href="{project}/index.html">{project.upper()}</a></td>'
                    f'<td>{fraction(report["lines"])}</td><td>{fraction(report["branch_records"])}</td><td>{fraction(report["non_throw_branch_records"])}</td></tr>')
        files = [table_header]
        for name, entry in report['files'].items():
            source_html(root, project_dir, name, entry)
            link = quote('source/' + name + '.html')
            files.append(f'<tr><td><a href="{link}">{escape(name)}</a></td>'
                         f'<td>{fraction(entry)}</td><td>{fraction(entry["branch_records"])}</td><td>{fraction(entry["non_throw_branch_records"])}</td></tr>')
        files.append('</tbody></table>')
        html_page(project_dir / 'index.html', f'{project.upper()} code coverage',
                  '<p><a href="../index.html">All projects</a></p>'
                  f'<p>Lines: {fraction(report["lines"])} | Branch records: {fraction(report["branch_records"])} | Non-throw records: {fraction(report["non_throw_branch_records"])}</p>'
                  f'<p>{HTML_NOTE}</p>' + '\n'.join(files), '../style.css')
    rows.append('</tbody></table>')
    project_title = ' / '.join(project.upper() for project in reports)
    html_page(output / 'index.html', f'{project_title} code coverage',
              f'<p>{HTML_NOTE}</p>' + '\n'.join(rows), 'style.css')


def write_project_html(root, output, reports):
    """Give each downloadable project archive its own index and stylesheet."""
    for project, report in reports.items():
        write_html(root, output / project, {project: report})


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--gcov', default='gcov')
    parser.add_argument('--jobs', type=int, default=1, help='Maximum simultaneous gcov reports (default: 1)')
    parser.add_argument('--project', choices=(*PROJECTS, 'both'), default='lo6rs')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--summary', type=Path, help='Write a Markdown summary')
    parser.add_argument('--html', type=Path, help='Write a browsable HTML report directory')
    parser.add_argument('--project-html', type=Path, help='Write separate self-contained project report directories')
    args = parser.parse_args()
    if args.jobs < 1:
        parser.error('--jobs must be positive')
    root = Path(__file__).resolve().parents[2]
    projects = tuple(PROJECTS) if args.project == 'both' else (args.project,)
    reports = collect(root, args.build, args.gcov, projects, jobs=args.jobs)
    report = reports if args.project == 'both' else reports[args.project]
    text = json.dumps(report, indent=2) + '\n'
    if args.output:
        args.output.write_text(text, encoding='utf-8')
    else:
        print(text, end='')
    if args.summary:
        args.summary.write_text(markdown(reports), encoding='utf-8')
    if args.html:
        write_html(root, args.html, reports)
    if args.project_html:
        write_project_html(root, args.project_html, reports)


if __name__ == '__main__':
    main()
