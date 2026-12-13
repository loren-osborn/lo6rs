#!/usr/bin/env python3
"""Compare gcov reports from like-for-like builds of the same source revision.

Default: require complete report equality (e.g. a cache qualification).
The relaxed policies are explicit experiment tools, not publication gates.
They retain branch and object-report differences in the output. They cannot
establish behavioral equivalence: run identical tests and verify flags too.
"""
import argparse
import json
from pathlib import Path
import sys


BRANCH_METRICS = ('branch_records', 'non_throw_branch_records',
                  'throw_branch_records', 'unclassified_branch_records')


def require(condition, message):
    if not condition:
        raise ValueError(message)


def counts(value, label):
    require(isinstance(value, dict) and value.keys() == {'hit', 'total'} and
            all(type(n) is int for n in value.values()) and
            0 <= value['hit'] <= value['total'], f'{label}: invalid counts')
    return value


def sum_counts(values):
    result = {'hit': 0, 'total': 0}
    for value in values:
        for key in result:
            result[key] += value[key]
    return result


def line_sets(project, report):
    """Validate report line inventories rather than trusting aggregate totals."""
    measured, covered = set(), set()
    for path, entry in report['files'].items():
        groups = []
        for key in ('covered_lines', 'uncovered_lines'):
            lines = entry[key]
            require(isinstance(lines, list) and all(type(n) is int and n > 0 for n in lines),
                    f'{project}/{path}: invalid {key}')
            group = {(path, n) for n in lines}
            require(len(group) == len(lines), f'{project}/{path}: duplicate {key}')
            groups.append(group)
        hit, miss = groups
        require(not hit & miss, f'{project}/{path}: overlapping line inventories')
        require(hit or miss, f'{project}/{path}: empty file inventory')
        require(entry['hit'] == len(hit) and entry['total'] == len(hit | miss),
                f'{project}/{path}: inconsistent file totals')
        for metric in BRANCH_METRICS:
            counts(entry[metric], f'{project}/{path}/{metric}')
        for key, metric in (('line_branches', 'branch_records'),
                            ('line_non_throw_branches', 'non_throw_branch_records')):
            records = entry[key]
            require(isinstance(records, dict), f'{project}/{path}: invalid {key}')
            numbers = {str(n) for _, n in hit | miss}
            require(all(str(n) in numbers for n in records),
                    f'{project}/{path}: branch outside measured inventory')
            require(sum_counts(counts(value, f'{project}/{path}/{key}/{n}')
                               for n, value in records.items()) == entry[metric],
                    f'{project}/{path}: inconsistent {key}')
        covered.update(hit)
        measured.update(hit | miss)
    require(covered and report['lines'] == {'hit': len(covered), 'total': len(measured)},
            f'{project}: missing execution or inconsistent project totals')
    for metric in BRANCH_METRICS:
        require(counts(report[metric], f'{project}/{metric}') ==
                sum_counts(entry[metric] for entry in report['files'].values()),
                f'{project}: inconsistent {metric}')
    require(all(type(report[key]) is int for key in ('object_reports', 'executed_object_reports')) and
            0 < report['executed_object_reports'] <= report['object_reports'],
            f'{project}: invalid executed object-report count')
    return measured, covered


def compare(baseline, candidate):
    """Return deterministic source-line differences and branch metric evidence."""
    require(isinstance(baseline, dict) and isinstance(candidate, dict) and baseline and
            baseline.keys() == candidate.keys() and baseline.keys() <= {'lo6rs', 'ilcpl'},
            'reports must contain the same nonempty set of known projects')
    projects = {}
    for project in sorted(baseline):
        before, after = baseline[project], candidate[project]
        old_lines, old_hits = line_sets(project, before)
        new_lines, new_hits = line_sets(project, after)
        differences = {
            'removed_measured': sorted(old_lines - new_lines),
            'added_measured': sorted(new_lines - old_lines),
            'lost_covered': sorted(old_hits - new_hits),
            'newly_covered': sorted(new_hits - old_hits),
        }
        # Branch counts are per-TU records, not source-level decision coverage.
        # Retain before/after totals and explicitly detect changes below them.
        metrics = ('lines', 'object_reports', 'executed_object_reports', *BRANCH_METRICS)
        branch_files = sorted(path for path in before['files'].keys() | after['files'].keys()
                              if any(before['files'].get(path, {}).get(key) !=
                                     after['files'].get(path, {}).get(key)
                                     for key in (*BRANCH_METRICS, 'line_branches',
                                                 'line_non_throw_branches')))
        projects[project] = {
            **differences,
            'before': {key: before[key] for key in metrics},
            'after': {key: after[key] for key in metrics},
            'changed_branch_files': branch_files,
        }
    return {'exact': baseline == candidate, 'projects': projects}


def qualifies(comparison, policy):
    if policy == 'exact':
        return comparison['exact']
    require(policy in ('lines', 'no-line-loss'), 'unknown comparison policy')
    for project in comparison['projects'].values():
        if any(project[key] for key in ('removed_measured', 'added_measured', 'lost_covered')):
            return False
        if policy == 'lines' and project['newly_covered']:
            return False
    return True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('baseline', type=Path)
    parser.add_argument('candidate', type=Path)
    parser.add_argument('--require', choices=('exact', 'lines', 'no-line-loss'), default='exact',
                        help='exact report, exact source lines/hits, or same inventory/no lost hits')
    parser.add_argument('--project', choices=('lo6rs', 'ilcpl'),
                        help='project identity for legacy flat single-project reports')
    args = parser.parse_args()
    try:
        baseline = json.loads(args.baseline.read_text(encoding='utf-8'))
        candidate = json.loads(args.candidate.read_text(encoding='utf-8'))
        if args.project:
            baseline, candidate = {args.project: baseline}, {args.project: candidate}
        comparison = compare(baseline, candidate)
        accepted = qualifies(comparison, args.require)
    except (OSError, ValueError, KeyError, TypeError, AttributeError) as error:
        parser.error(f'invalid coverage report: {error}')
    print(json.dumps({**comparison, 'policy': args.require, 'accepted': accepted}, indent=2))
    return 0 if accepted else 1


if __name__ == '__main__':
    sys.exit(main())
