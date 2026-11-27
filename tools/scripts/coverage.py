#!/usr/bin/env python3
"""Summarize GCC gcov JSON records under a dedicated LO6RS coverage build.

Lines are merged by source path and line number. Branches are reported per
translation-unit record (not falsely deduplicated across template instances).
Only LO6RS public headers, src and example files are included. No .gcda means
that translation unit has not been exercised; this is not full-repo coverage.
"""
import argparse
import gzip
import json
from pathlib import Path
import subprocess
import tempfile


def summarize(root, build, gcov):
    lines = {}
    branch_total = branch_hit = objects = 0
    with tempfile.TemporaryDirectory() as temporary:
        work = Path(temporary)
        for data in sorted(build.rglob('*.gcda')):
            if not data.with_suffix('.gcno').is_file():
                continue
            for previous in work.glob('*.gcov.json.gz'):
                previous.unlink()
            subprocess.run([gcov, '-j', '-b', '-c', str(data)], cwd=work,
                           check=True, stdout=subprocess.DEVNULL)
            for report in work.glob('*.gcov.json.gz'):
                objects += 1
                with gzip.open(report, 'rt') as stream:
                    document = json.load(stream)
                directory = Path(document['current_working_directory'])
                for source in document['files']:
                    path = (directory / source['file']).resolve()
                    if not path.is_relative_to(root):
                        continue
                    name = path.relative_to(root).as_posix()
                    if not name.startswith(('include/lo6rs/', 'src/', 'example/', 'examples/')):
                        continue
                    counts = lines.setdefault(name, {})
                    for line in source['lines']:
                        n = line['line_number']
                        counts[n] = counts.get(n, False) or line['count'] > 0
                        branches = line.get('branches', [])
                        branch_total += len(branches)
                        branch_hit += sum(branch['count'] > 0 for branch in branches)
    if not lines:
        raise RuntimeError('no LO6RS coverage data; build and execute instrumented tests first')
    totals = {name: {'hit': sum(values.values()), 'total': len(values)} for name, values in sorted(lines.items())}
    return {'executed_object_reports': objects, 'lines': {'hit': sum(x['hit'] for x in totals.values()), 'total': sum(x['total'] for x in totals.values())}, 'branch_records': {'hit': branch_hit, 'total': branch_total}, 'files': totals}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('build', type=Path)
    parser.add_argument('--gcov', default='gcov')
    parser.add_argument('--output', type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[2]
    report = summarize(root, args.build.resolve(), args.gcov)
    text = json.dumps(report, indent=2) + '\n'
    if args.output:
        args.output.write_text(text)
    else:
        print(text, end='')


if __name__ == '__main__':
    main()
