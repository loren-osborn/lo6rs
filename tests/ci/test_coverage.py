"""Regression tests for the gcov report and independent project totals."""
import gzip
import importlib.util
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / 'tools/scripts/coverage.py'
spec = importlib.util.spec_from_file_location('coverage_report', SCRIPT)
coverage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(coverage)


def source(path, lines):
    return {'file': path, 'lines': [
        {'line_number': number, 'count': count,
         'branches': [{'count': branch} for branch in branches]}
        for number, count, branches in lines]}


class CoverageTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.build = self.root / 'build'
        self.build.mkdir()
        self.documents = {}

    def add_object(self, name, sources, executed=True):
        notes = self.build / (name + '.gcno')
        notes.touch()
        if executed:
            notes.with_suffix('.gcda').touch()
        self.documents[notes] = {'current_working_directory': str(self.root), 'files': sources}

    def fake_gcov(self, args, cwd, **kwargs):
        self.assertEqual(args[:4], ['gcov', '-j', '-b', '-c'])
        with gzip.open(cwd / 'object.gcov.json.gz', 'wt') as stream:
            json.dump(self.documents[Path(args[-1])], stream)

    def collect(self, projects=('lo6rs', 'ilcpl')):
        with patch.object(coverage.subprocess, 'run', side_effect=self.fake_gcov):
            return coverage.collect(self.root, self.build, 'gcov', projects)

    def test_separate_totals_and_unexecuted_notes(self):
        self.add_object('one', [source('include/lo6rs/x.hpp', [(10, 1, [1, 0]), (11, 0, [])]),
                                source('ILCPL/include/ilcpl/x.hpp', [(10, 1, [1, 1])]),
                                source('tests/fixture.cpp', [(1, 1, [1])]),
                                source('/usr/include/system.hpp', [(1, 1, [])])])
        self.add_object('two', [source('include/lo6rs/x.hpp', [(10, 0, [0, 0]), (11, 1, [])]),
                                source('ILCPL/tests/test.cpp', [(1, 1, [])])])
        self.add_object('never_run', [source('src/adapter.cpp', [(1, 0, [0, 0])]),
                                      source('ILCPL/include/ilcpl/y.hpp', [(1, 0, [])])], executed=False)
        reports = self.collect()
        lo6rs, ilcpl = reports['lo6rs'], reports['ilcpl']
        self.assertEqual(lo6rs['lines'], {'hit': 2, 'total': 3})
        self.assertEqual(lo6rs['branch_records'], {'hit': 1, 'total': 6})
        self.assertEqual(lo6rs['object_reports'], 3)
        self.assertEqual(lo6rs['executed_object_reports'], 2)
        self.assertEqual(lo6rs['files']['src/adapter.cpp']['uncovered_lines'], [1])
        self.assertEqual(ilcpl['lines'], {'hit': 1, 'total': 2})
        self.assertEqual(ilcpl['branch_records'], {'hit': 2, 'total': 2})
        self.assertEqual(ilcpl['object_reports'], 2)
        self.assertEqual(ilcpl['executed_object_reports'], 1)
        self.assertEqual(set(lo6rs['files']), {'include/lo6rs/x.hpp', 'src/adapter.cpp'})
        self.assertEqual(set(ilcpl['files']), {'ILCPL/include/ilcpl/x.hpp', 'ILCPL/include/ilcpl/y.hpp'})
        self.assertIn('| ILCPL | 1/2 (50.00%) | 2/2 (100.00%) | 2/2 (100.00%) |', coverage.markdown(reports))

    def test_exception_branch_filter_preserves_raw_counts(self):
        name = 'src/fixture.cpp'
        path = self.root / name
        path.parent.mkdir()
        path.write_text('call();\nif (x) {}\n')
        first = source(name, [(1, 1, []), (2, 1, [])])
        first['lines'][0]['branches'] = [
            {'count': 1, 'throw': False}, {'count': 0, 'throw': True},
            {'count': 1, 'throw': True}, {'count': 0}]
        first['lines'][1]['branches'] = [{'count': 0, 'throw': False}]
        self.add_object('one', [first])
        self.add_object('two', [source(name, [(2, 0, [0, 1])])], executed=False)
        report = self.collect(('lo6rs',))['lo6rs']
        entry = report['files'][name]
        self.assertEqual(report['branch_records'], {'hit': 3, 'total': 7})
        self.assertEqual(report['non_throw_branch_records'], {'hit': 2, 'total': 5})
        self.assertEqual(report['throw_branch_records'], {'hit': 1, 'total': 2})
        self.assertEqual(report['unclassified_branch_records'], {'hit': 1, 'total': 3})
        self.assertEqual(entry['line_non_throw_branches'][1], {'hit': 1, 'total': 2})
        self.assertEqual(entry['line_non_throw_branches'][2], {'hit': 1, 'total': 3})
        self.assertIn('2/5 (40.00%)', coverage.markdown({'lo6rs': report}))
        output = self.build / 'html'
        coverage.write_html(self.root, output, {'lo6rs': report})
        for page in ('index.html', 'lo6rs/index.html', 'lo6rs/source/src/fixture.cpp.html'):
            html = (output / page).read_text()
            self.assertIn('2/5 (40.00%)', html)
        self.assertIn('href="#L1"', (output / 'lo6rs/source/src/fixture.cpp.html').read_text())

    def test_html_browsable_source_and_consistent_totals(self):
        name = 'include/lo6rs/a & b.hpp'
        other = 'ILCPL/include/ilcpl/a.hpp'
        for filename in (name, other):
            path = self.root / filename
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('// comment\nif (x < 2 && y > 0) {}\nreturn 0;\n<script>\n', encoding='utf-8')
        self.add_object('one', [source(name, [(2, 1, [1, 0]), (3, 0, [])]),
                                source(other, [(3, 1, [])])])
        self.add_object('two', [source(name, [(2, 0, [0, 1])])])
        reports = self.collect()
        entry = reports['lo6rs']['files'][name]
        self.assertEqual(entry['covered_lines'], [2])
        self.assertEqual(entry['line_branches'][2], {'hit': 2, 'total': 4})
        output = self.build / 'html'
        coverage.write_html(self.root, output, reports)
        index = (output / 'index.html').read_text()
        self.assertIn('lo6rs/index.html', index)
        self.assertIn('ilcpl/index.html', index)
        self.assertIn('1/2 (50.00%)', index)
        project = (output / 'lo6rs/index.html').read_text()
        self.assertIn('source/include/lo6rs/a%20%26%20b.hpp.html', project)
        page = (output / 'lo6rs/source' / (name + '.html')).read_text()
        self.assertIn('id="L1" class="unmeasured"', page)
        self.assertIn('id="L2" class="covered"', page)
        self.assertIn('id="L3" class="uncovered"', page)
        self.assertIn('id="L4" class="unmeasured"', page)
        self.assertIn('if (x &lt; 2 &amp;&amp; y &gt; 0) {}', page)
        self.assertIn('&lt;script&gt;', page)
        self.assertNotIn('<script>', page)
        self.assertIn('2/4 (50.00%)', page)
        self.assertIn('href="#L3"', page)
        self.assertIn('href="../../../index.html"', page)
        self.assertTrue((output / 'ilcpl/source' / (other + '.html')).is_file())
        self.assertTrue((output / 'style.css').is_file())

    def test_html_missing_source_fails(self):
        self.add_object('one', [source('include/lo6rs/missing.hpp', [(1, 1, [])])])
        with self.assertRaises(FileNotFoundError):
            coverage.write_html(self.root, self.build / 'html', self.collect(('lo6rs',)))

    def test_html_mismatched_source_line_fails(self):
        path = self.root / 'src/a.cpp'
        path.parent.mkdir()
        path.write_text('int a;\n')
        self.add_object('one', [source('src/a.cpp', [(2, 1, [])])])
        with self.assertRaisesRegex(RuntimeError, 'source line'):
            coverage.write_html(self.root, self.build / 'html', self.collect(('lo6rs',)))

    def test_html_single_project_and_zero_branches(self):
        path = self.root / 'src/a.cpp'
        path.parent.mkdir()
        path.write_text('int a;\n')
        self.add_object('one', [source('src/a.cpp', [(1, 1, [])])])
        output = self.build / 'html'
        coverage.write_html(self.root, output, self.collect(('lo6rs',)))
        self.assertNotIn('ilcpl/index.html', (output / 'index.html').read_text())
        self.assertIn('0/0 (n/a)', (output / 'lo6rs/index.html').read_text())

    def test_missing_project_fails(self):
        self.add_object('one', [source('include/lo6rs/x.hpp', [(1, 1, [])])])
        with self.assertRaisesRegex(RuntimeError, 'ILCPL'):
            self.collect()
        self.assertEqual(self.collect(('lo6rs',))['lo6rs']['lines']['hit'], 1)

    def test_no_execution_data_fails(self):
        self.add_object('one', [source('include/lo6rs/x.hpp', [(1, 0, [])])], executed=False)
        with self.assertRaisesRegex(RuntimeError, 'LO6RS'):
            self.collect(('lo6rs',))

    def test_empty_inventory_fails(self):
        with self.assertRaisesRegex(RuntimeError, 'LO6RS'):
            self.collect(('lo6rs',))

    def test_missing_json_fails(self):
        self.add_object('one', [])
        with patch.object(coverage.subprocess, 'run'):
            with self.assertRaisesRegex(RuntimeError, 'no JSON'):
                coverage.collect(self.root, self.build, 'gcov', ('lo6rs',))

    def test_gcov_failure_propagates(self):
        self.add_object('one', [])
        with patch.object(coverage.subprocess, 'run', side_effect=subprocess.CalledProcessError(1, 'gcov')):
            with self.assertRaises(subprocess.CalledProcessError):
                coverage.collect(self.root, self.build, 'gcov', ('lo6rs',))

    def test_zero_branches(self):
        self.assertEqual(coverage.fraction({'hit': 0, 'total': 0}), '0/0 (n/a)')


if __name__ == '__main__':
    unittest.main()
