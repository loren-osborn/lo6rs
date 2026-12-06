#!/usr/bin/env python3
"""Reject missing ILCPL coverage in the parent CTest inventory and results."""

import argparse
import collections
import json
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

# All current compiler-matrix entries support the no-runtime variants.
CONTRACTS = (
    'type_identity', 'type_catalog', 'type_names', 'boundary_values',
    'conversions', 'native_functions', 'native_object_functions', 'enum_invocation',
    'overloads', 'object_handles', 'native_objects', 'native_reference_returns',
    'native_ownership', 'native_inheritance', 'native_classes', 'callables', 'shared_state',
)
NODE = {'ilcpl.node_contract', 'ilcpl.node_contract_no_runtime'}


def required_tests(node):
    names = {'ilcpl.project_smoke', 'ilcpl.build_contract', 'ilcpl.install_contract', 'ilcpl.doxygen_markdown_tools', 'ilcpl.compiler_policy'}
    for name in CONTRACTS:
        names.update(('ilcpl.' + name, 'ilcpl.' + name + '_no_runtime'))
    return names | NODE if node else names


def check(inventory, results, node):
    tests = [test['name'] for test in inventory['tests'] if test['name'].startswith('ilcpl.')]
    counts = collections.Counter(tests)
    names = set(counts)
    errors = []
    missing = required_tests(node) - names
    if missing:
        errors.append('Missing ILCPL tests: ' + ', '.join(sorted(missing)))
    duplicates = {name for name, count in counts.items() if count != 1}
    if duplicates:
        errors.append('Duplicate ILCPL tests: ' + ', '.join(sorted(duplicates)))
    if not node and names & NODE:
        errors.append('Unexpected ILCPL Node tests in core profile')
    if results is not None:
        cases = collections.defaultdict(list)
        for case in results.iter('testcase'):
            name = case.get('name', '')
            if name.startswith('ilcpl.'):
                cases[name].append(case)
        for name in sorted(names | set(cases)):
            if name not in names or len(cases[name]) != 1:
                errors.append('Expected exactly one result for registered test: ' + name)
            elif (cases[name][0].get('status') in ('notrun', 'disabled') or
                  any(cases[name][0].find(tag) is not None for tag in ('skipped', 'failure', 'error'))):
                errors.append('ILCPL test did not pass: ' + name)
    return errors


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('inventory', type=Path)
    parser.add_argument('--results', type=Path)
    parser.add_argument('--node', action='store_true', help='Require Node integration tests')
    args = parser.parse_args()
    try:
        inventory = json.loads(args.inventory.read_text(encoding='utf-8'))
        results = ET.parse(args.results) if args.results else None
        errors = check(inventory, results, args.node)
    except (OSError, ValueError, KeyError, TypeError, ET.ParseError) as exc:
        errors = [f'Cannot verify ILCPL tests: {exc}']
    if errors:
        print('\n'.join(errors), file=sys.stderr)
        return 1
    print('ILCPL test coverage verified' + (' (including Node)' if args.node else ' (core)'))
    return 0


if __name__ == '__main__':
    sys.exit(main())
