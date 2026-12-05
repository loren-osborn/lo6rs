#!/usr/bin/env python3
"""Summarize GCC gcov JSON records from a dedicated instrumented build.

Lines are merged by source path and line number. Branches are counted per
translation-unit record (not deduplicated across template instances). Compiled
but unexecuted objects contribute zero counts. Uncompiled code is not measured.
"""
import argparse
import gzip
import json
from pathlib import Path
import subprocess
import tempfile


PROJECTS = {
    'lo6rs': ('include/lo6rs/', 'src/', 'examples/'),
    'ilcpl': ('ILCPL/include/ilcpl/', 'ILCPL/src/', 'ILCPL/examples/'),
}


def hit_total(hit, total):
    return {'hit': hit, 'total': total}


def collect(root, build, gcov, projects):
    root = root.resolve()
    build = build.resolve()
    stats = {project: {'files': {}, 'object_reports': 0,
                       'executed_object_reports': 0} for project in projects}
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        for notes in sorted(build.rglob('*.gcno')):
            # Passing the notes file includes zero-count records when no data
            # file was written (e.g. an executable never launched by CTest).
            data_exists = notes.with_suffix('.gcda').is_file()
            for previous in work.glob('*.gcov.json.gz'):
                previous.unlink()
            subprocess.run([gcov, '-j', '-b', '-c', str(notes)], cwd=work,
                           check=True, stdout=subprocess.DEVNULL)
            reports = list(work.glob('*.gcov.json.gz'))
            if not reports:
                raise RuntimeError(f'gcov produced no JSON for {notes}')
            for report in reports:
                with gzip.open(report, 'rt') as stream:
                    document = json.load(stream)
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
                    entry = stats[project]['files'].setdefault(name, {'lines': {}, 'branch_hit': 0, 'branch_total': 0})
                    for line in source['lines']:
                        n = line['line_number']
                        entry['lines'][n] = entry['lines'].get(n, False) or line['count'] > 0
                        branches = line.get('branches', [])
                        entry['branch_total'] += len(branches)
                        entry['branch_hit'] += sum(branch['count'] > 0 for branch in branches)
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
                           'branch_records': hit_total(entry['branch_hit'], entry['branch_total'])}
        lines = hit_total(sum(x['hit'] for x in files.values()), sum(x['total'] for x in files.values()))
        if not lines['total'] or not lines['hit'] or not stat['executed_object_reports']:
            raise RuntimeError(f'no executed {project.upper()} coverage data; build and execute instrumented tests first')
        result[project] = {
            'object_reports': stat['object_reports'],
            'executed_object_reports': stat['executed_object_reports'],
            'lines': lines,
            'branch_records': hit_total(sum(x['branch_records']['hit'] for x in files.values()),
                                        sum(x['branch_records']['total'] for x in files.values())),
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
            '| Project | Source lines hit | Branch records taken |', '| --- | ---: | ---: |']
    for project, report in reports.items():
        rows.append(f"| {project.upper()} | {fraction(report['lines'])} | {fraction(report['branch_records'])} |")
    rows += ['', 'Lines are merged across translation units; branches are per-record, including template instances.',
             'Compiled objects without execution data count as uncovered. Uncompiled code is not measured.',
             'Library headers, adapter sources and examples are included; test and external sources are excluded.', '']
    return '\n'.join(rows)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--gcov', default='gcov')
    parser.add_argument('--project', choices=(*PROJECTS, 'both'), default='lo6rs')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--summary', type=Path, help='Write a Markdown summary')
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    projects = tuple(PROJECTS) if args.project == 'both' else (args.project,)
    reports = collect(root, args.build, args.gcov, projects)
    report = reports if args.project == 'both' else reports[args.project]
    text = json.dumps(report, indent=2) + '\n'
    if args.output:
        args.output.write_text(text, encoding='utf-8')
    else:
        print(text, end='')
    if args.summary:
        args.summary.write_text(markdown(reports), encoding='utf-8')


if __name__ == '__main__':
    main()
