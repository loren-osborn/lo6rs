"""Regression tests for the gcov report and independent project totals."""
import copy
import gzip
import importlib.util
import json
import shutil
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET
from unittest.mock import patch

SCRIPT = Path(__file__).resolve().parents[2] / 'tools/scripts/coverage.py'
spec = importlib.util.spec_from_file_location('coverage_report', SCRIPT)
coverage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(coverage)

comparison_spec = importlib.util.spec_from_file_location(
    'coverage_compare', SCRIPT.with_name('coverage-compare.py'))
comparison = importlib.util.module_from_spec(comparison_spec)
comparison_spec.loader.exec_module(comparison)

publication_spec = importlib.util.spec_from_file_location(
    'coverage_publication', SCRIPT.with_name('coverage-publication.py'))
publication = importlib.util.module_from_spec(publication_spec)
publication_spec.loader.exec_module(publication)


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

    def collect(self, projects=('lo6rs', 'ilcpl'), jobs=1):
        with patch.object(coverage.subprocess, 'run', side_effect=self.fake_gcov):
            return coverage.collect(self.root, self.build, 'gcov', projects, jobs=jobs)

    def test_separate_totals_and_unexecuted_notes(self):
        self.add_object('one', [source('include/lo6rs/x.hpp', [(10, 1, [1, 0]), (11, 0, [])]),
                                source('embedded/ilcpl/include/ilcpl/x.hpp', [(10, 1, [1, 1])]),
                                source('tests/fixture.cpp', [(1, 1, [1])]),
                                source('/usr/include/system.hpp', [(1, 1, [])])])
        self.add_object('two', [source('include/lo6rs/x.hpp', [(10, 0, [0, 0]), (11, 1, [])]),
                                source('embedded/ilcpl/tests/test.cpp', [(1, 1, [])])])
        self.add_object('never_run', [source('src/adapter.cpp', [(1, 0, [0, 0])]),
                                      source('embedded/ilcpl/include/ilcpl/y.hpp', [(1, 0, [])])], executed=False)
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
        self.assertEqual(set(ilcpl['files']), {'embedded/ilcpl/include/ilcpl/x.hpp', 'embedded/ilcpl/include/ilcpl/y.hpp'})
        self.assertIn('| ILCPL | 1/2 (50.00%) | 2/2 (100.00%) | 2/2 (100.00%) |', coverage.markdown(reports))

    def test_compare_exact_and_branch_changes(self):
        self.add_object('one', [source('include/lo6rs/a.hpp', [(1, 1, [1, 0]), (2, 0, [])]),
                                source('embedded/ilcpl/include/ilcpl/a.hpp', [(5, 1, [1])])])
        before = self.collect()
        exact = comparison.compare(before, copy.deepcopy(before))
        self.assertTrue(comparison.qualifies(exact, 'exact'))
        self.add_object('two', [source('include/lo6rs/a.hpp', [(1, 0, [0, 0])])])
        changed = comparison.compare(before, self.collect())
        self.assertFalse(comparison.qualifies(changed, 'exact'))
        self.assertTrue(comparison.qualifies(changed, 'lines'))
        self.assertEqual(changed['projects']['lo6rs']['changed_branch_files'], ['include/lo6rs/a.hpp'])
        self.assertEqual(changed['projects']['ilcpl']['changed_branch_files'], [])

    def test_compare_equal_totals_can_hide_line_loss(self):
        name = 'include/lo6rs/a.hpp'
        self.add_object('one', [source(name, [(1, 1, []), (2, 0, []), (3, 1, [])])])
        before = self.collect(('lo6rs',))
        self.add_object('one', [source(name, [(1, 0, []), (2, 1, []), (4, 1, [])])])
        after = self.collect(('lo6rs',))
        self.assertEqual(before['lo6rs']['lines'], after['lo6rs']['lines'])
        delta = comparison.compare(before, after)
        project = delta['projects']['lo6rs']
        self.assertEqual(project['removed_measured'], [(name, 3)])
        self.assertEqual(project['added_measured'], [(name, 4)])
        self.assertEqual(project['lost_covered'], [(name, 1), (name, 3)])
        self.assertEqual(project['newly_covered'], [(name, 2), (name, 4)])
        self.assertFalse(comparison.qualifies(delta, 'no-line-loss'))

    def test_compare_new_hits_and_uncovered_inventory_loss(self):
        name = 'include/lo6rs/a.hpp'
        self.add_object('one', [source(name, [(1, 1, []), (2, 0, []), (3, 0, [])])])
        before = self.collect(('lo6rs',))
        self.add_object('one', [source(name, [(1, 1, []), (2, 1, []), (3, 0, [])])])
        delta = comparison.compare(before, self.collect(('lo6rs',)))
        self.assertTrue(comparison.qualifies(delta, 'no-line-loss'))
        self.assertFalse(comparison.qualifies(delta, 'lines'))
        self.add_object('one', [source(name, [(1, 1, []), (2, 1, [])])])
        delta = comparison.compare(before, self.collect(('lo6rs',)))
        self.assertEqual(delta['projects']['lo6rs']['lost_covered'], [])
        self.assertFalse(comparison.qualifies(delta, 'no-line-loss'))

    def test_compare_rejects_inconsistent_or_missing_reports(self):
        name = 'include/lo6rs/a.hpp'
        self.add_object('one', [source(name, [(1, 1, []), (2, 0, [])])])
        before = self.collect(('lo6rs',))
        for invalid in ({}, {'ilcpl': before['lo6rs']}):
            with self.assertRaises(ValueError):
                comparison.compare(before, invalid)
        for key, lines in (('covered_lines', [1, 1]), ('covered_lines', [2]),
                           ('uncovered_lines', [0]), ('uncovered_lines', [True]),
                           ('uncovered_lines', [])):
            invalid = copy.deepcopy(before)
            invalid['lo6rs']['files'][name][key] = lines
            with self.subTest(key=key, lines=lines), self.assertRaises(ValueError):
                comparison.compare(before, invalid)

    def test_compare_rejects_incomplete_branch_evidence(self):
        name = 'include/lo6rs/a.hpp'
        self.add_object('one', [source(name, [(1, 1, [1, 0])])])
        before = self.collect(('lo6rs',))
        for key, replacement in (('branch_records', {'hit': 3, 'total': 2}),
                                 ('line_branches', {}),
                                 ('line_branches', {2: {'hit': 1, 'total': 2}})):
            invalid = copy.deepcopy(before)
            invalid['lo6rs']['files'][name][key] = replacement
            with self.subTest(key=key, replacement=replacement), self.assertRaises(ValueError):
                comparison.compare(invalid, invalid)
        invalid = copy.deepcopy(before)
        del invalid['lo6rs']['files'][name]['line_branches']
        with self.assertRaises(KeyError):
            comparison.compare(invalid, invalid)

    def test_compare_cli_default_fails_on_branch_change(self):
        name = 'include/lo6rs/a.hpp'
        self.add_object('one', [source(name, [(1, 1, [1, 0])])])
        before = self.build / 'before.json'
        after = self.build / 'after.json'
        before.write_text(json.dumps(self.collect(('lo6rs',))))
        self.add_object('two', [source(name, [(1, 0, [0, 0])])])
        after.write_text(json.dumps(self.collect(('lo6rs',))))
        command = [sys.executable, '-B', '-S', str(SCRIPT.with_name('coverage-compare.py')),
                   str(before), str(after)]
        strict = subprocess.run(command, capture_output=True, text=True)
        self.assertEqual(strict.returncode, 1, strict.stderr)
        self.assertFalse(json.loads(strict.stdout)['accepted'])
        relaxed = subprocess.run(command + ['--require', 'lines'], capture_output=True, text=True)
        self.assertEqual(relaxed.returncode, 0, relaxed.stderr)
        self.assertTrue(json.loads(relaxed.stdout)['accepted'])
        before.write_text(json.dumps(json.loads(before.read_text())['lo6rs']))
        after.write_text(json.dumps(json.loads(after.read_text())['lo6rs']))
        flat = subprocess.run(command + ['--project', 'lo6rs', '--require', 'lines'],
                              capture_output=True, text=True)
        self.assertEqual(flat.returncode, 0, flat.stderr)
        after.write_text('{}')
        invalid = subprocess.run(command + ['--project', 'lo6rs'], capture_output=True, text=True)
        self.assertEqual(invalid.returncode, 2)
        self.assertEqual(invalid.stdout, '')

    def test_parallel_matches_serial_with_colliding_basenames(self):
        for directory in ('a', 'b', 'c'):
            (self.build / directory).mkdir()
        self.add_object('a/same', [source('include/lo6rs/a.hpp', [(1, 1, [1, 0]), (2, 0, [])]),
                                  source('embedded/ilcpl/include/ilcpl/a.hpp', [(3, 1, [1])])])
        self.add_object('b/same', [source('include/lo6rs/a.hpp', [(1, 0, [0, 1]), (2, 1, [])])])
        self.add_object('c/same', [source('include/lo6rs/b.hpp', [(4, 0, [])])], executed=False)
        serial = self.collect()
        for jobs in (2, 3, 5):
            self.assertEqual(self.collect(jobs=jobs), serial)

    def test_parallel_propagates_gcov_failure(self):
        self.add_object('one', [source('include/lo6rs/a.hpp', [(1, 1, [])])])
        self.add_object('two', [source('include/lo6rs/a.hpp', [(2, 0, [])])])
        def fail_second(args, cwd, **kwargs):
            if Path(args[-1]).stem == 'two':
                raise subprocess.CalledProcessError(1, 'gcov')
            self.fake_gcov(args, cwd, **kwargs)
        with patch.object(coverage.subprocess, 'run', side_effect=fail_second):
            with self.assertRaises(subprocess.CalledProcessError):
                coverage.collect(self.root, self.build, 'gcov', ('lo6rs',), jobs=2)
        with self.assertRaises(ValueError):
            self.collect(jobs=0)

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
        other = 'embedded/ilcpl/include/ilcpl/a.hpp'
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

    def test_project_archives_are_self_contained(self):
        for name in ('src/a.cpp', 'embedded/ilcpl/include/ilcpl/a.hpp'):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text('int a;\n')
        self.add_object('one', [source('src/a.cpp', [(1, 1, [1, 0])]),
                                source('embedded/ilcpl/include/ilcpl/a.hpp', [(1, 1, [])])])
        output = self.build / 'projects'
        coverage.write_project_html(self.root, output, self.collect())
        for project, other in (('lo6rs', 'ilcpl'), ('ilcpl', 'lo6rs')):
            archive = output / project
            index = (archive / 'index.html').read_text()
            self.assertIn(f'{project}/index.html', index)
            self.assertNotIn(f'{other}/index.html', index)
            self.assertTrue((archive / 'style.css').is_file())
            self.assertTrue((archive / project / 'index.html').is_file())
            self.assertFalse((archive / other).exists())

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


class PublicationTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.output = Path(self.temp.name) / 'publication'
        self.reports = {
            'lo6rs': {'lines': {'hit': 3, 'total': 4},
                      'branch_records': {'hit': 1, 'total': 4},
                      'non_throw_branch_records': {'hit': 1, 'total': 2}},
            'ilcpl': {'lines': {'hit': 2, 'total': 3},
                      'branch_records': {'hit': 0, 'total': 0},
                      'non_throw_branch_records': {'hit': 0, 'total': 0}},
        }
        self.links = {project: f'https://github.com/owner/repo/actions/runs/123/artifacts/{n}'
                      for n, project in enumerate(('lo6rs', 'ilcpl'), 456)}

    def render(self):
        publication.write_publication(self.output, self.reports, 'owner/repo',
                                      'a' * 40, '123', self.links)

    def test_distinct_badges_and_download_links(self):
        self.render()
        self.assertEqual({p.name for p in self.output.iterdir()},
                         {'lo6rs.svg', 'ilcpl.svg', 'lo6rs.md', 'ilcpl.md', 'README.md'})
        for project, line, raw, branches in (('lo6rs', '75.00%', '25.00%', '50.00%'),
                                             ('ilcpl', '66.67%', 'n/a', 'n/a')):
            svg = ET.parse(self.output / f'{project}.svg').getroot()
            label = f'{project.upper()} coverage'
            value = f'lines {line}'
            ns = {'svg': 'http://www.w3.org/2000/svg'}
            self.assertEqual(svg.attrib['aria-label'], f'{label} | {value}')
            self.assertEqual(svg.find('svg:title', ns).text, f'{label} | {value}')
            self.assertEqual([node.text for node in svg.findall('.//svg:text', ns)],
                             [label, value])
            self.assertEqual(svg.attrib['width'], '215')
            page = (self.output / f'{project}.md').read_text()
            self.assertIn(self.links[project], page)
            other = 'ilcpl' if project == 'lo6rs' else 'lo6rs'
            self.assertNotIn(self.links[other], page)
            self.assertIn('index.html', page)
            self.assertIn('a' * 40, page)
            self.assertIn(f'| Source lines | {line} |', page)
            self.assertIn(f'| Raw branch records | {raw} |', page)
            self.assertIn(f'| Non-throw branch records | {branches} |', page)

    def test_line_badge_boundaries(self):
        for hit, total, expected in ((0, 0, 'n/a'), (0, 4, '0.00%'), (4, 4, '100.00%')):
            with self.subTest(hit=hit, total=total):
                svg = ET.fromstring(publication.badge('lo6rs', {'lines': {'hit': hit, 'total': total}}))
                self.assertEqual(svg.attrib['aria-label'], f'LO6RS coverage | lines {expected}')

    def test_readme_badges_link_to_project_reports(self):
        root = SCRIPT.parents[2]
        for path, projects in ((root / 'README.md', ('lo6rs', 'ilcpl')),
                               (root / 'embedded/ilcpl/README.md', ('ilcpl',))):
            readme = path.read_text(encoding='utf-8')
            for project in projects:
                with self.subTest(path=path, project=project):
                    self.assertIn(f'[![{project.upper()} line coverage][badge-{project}-coverage]]'
                                  f'[link-{project}-coverage]', readme)
                    self.assertIn(f'[badge-{project}-coverage]: https://raw.githubusercontent.com/'
                                  f'loren-osborn/lo6rs/coverage-publication/{project}.svg', readme)
                    self.assertIn(f'[link-{project}-coverage]: https://github.com/'
                                  f'loren-osborn/lo6rs/blob/coverage-publication/{project}.md', readme)

    def test_missing_report_is_rejected_before_writing(self):
        del self.reports['ilcpl']
        with self.assertRaisesRegex(ValueError, 'both project'):
            self.render()
        self.assertFalse(self.output.exists())

    def test_duplicate_artifact_is_rejected(self):
        self.links['ilcpl'] = self.links['lo6rs']
        with self.assertRaisesRegex(ValueError, 'own artifact'):
            self.render()
        self.assertFalse(self.output.exists())

    def test_wrong_run_or_external_artifact_is_rejected(self):
        for url in ('https://github.com/owner/repo/actions/runs/999/artifacts/457',
                    'https://example.com/owner/repo/actions/runs/123/artifacts/457', ''):
            with self.subTest(url=url):
                self.links['ilcpl'] = url
                with self.assertRaisesRegex(ValueError, 'artifact URL'):
                    self.render()
        self.assertFalse(self.output.exists())

    def test_bad_counts_rejected_before_writing(self):
        for metric in ('lines', 'branch_records', 'non_throw_branch_records'):
            original = self.reports['ilcpl'][metric]
            for hit, total in ((-1, 1), (2, 1), (1, 0), (True, 1)):
                with self.subTest(metric=metric, hit=hit, total=total):
                    self.reports['ilcpl'][metric] = {'hit': hit, 'total': total}
                    with self.assertRaisesRegex(ValueError, 'invalid coverage counts'):
                        self.render()
                    self.assertFalse(self.output.exists())
            self.reports['ilcpl'][metric] = original


@unittest.skipUnless(shutil.which('git') and shutil.which('bash'), 'Git and Bash required')
class BranchPublicationTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.remote = self.root / 'remote.git'
        self.source = self.root / 'source'
        self.output = self.root / 'snapshot'
        self.checkout = self.root / 'checkout'
        self.git('init', '--bare', '--initial-branch=main', self.remote)
        self.git('clone', self.remote, self.source)
        self.git('-C', self.source, 'config', 'user.name', 'Test')
        self.git('-C', self.source, 'config', 'user.email', 'test@example.invalid')
        (self.source / 'source.cpp').write_text('initial source\n')
        self.git('-C', self.source, 'add', 'source.cpp')
        self.git('-C', self.source, 'commit', '-m', 'Initial')
        self.git('-C', self.source, 'push', 'origin', 'main')
        self.revision = self.git('-C', self.source, 'rev-parse', 'HEAD')
        self.output.mkdir()
        for name in ('README.md', 'lo6rs.svg', 'lo6rs.md', 'ilcpl.svg', 'ilcpl.md'):
            (self.output / name).write_text(f'{name}: first snapshot\n')

    @staticmethod
    def git(*args):
        return subprocess.run(['git', *map(str, args)], text=True, capture_output=True,
                              check=True).stdout.strip()

    def publish(self, revision=None):
        if self.checkout.exists():
            shutil.rmtree(self.checkout)
        self.git('clone', self.remote, self.checkout)
        return subprocess.run(['bash', str(SCRIPT.with_name('publish-coverage.sh')),
                               str(self.checkout), str(self.output), revision or self.revision],
                              text=True, capture_output=True)

    def branch_head(self):
        return self.git('--git-dir', self.remote, 'rev-parse', 'coverage-publication')

    def test_publish_update_noop_and_stale_revision(self):
        result = self.publish()
        self.assertEqual(result.returncode, 0, result.stderr)
        first = self.branch_head()
        self.assertEqual(self.git('--git-dir', self.remote, 'ls-tree', '--name-only', first).splitlines(),
                         sorted(p.name for p in self.output.iterdir()))
        self.assertEqual(self.git('--git-dir', self.remote, 'rev-parse', 'main'), self.revision)
        self.assertEqual(self.publish().returncode, 0)
        self.assertEqual(self.branch_head(), first)
        (self.output / 'lo6rs.svg').write_text('second snapshot\n')
        result = self.publish()
        self.assertEqual(result.returncode, 0, result.stderr)
        second = self.branch_head()
        self.assertNotEqual(first, second)
        self.assertEqual(self.git('--git-dir', self.remote, 'rev-parse', f'{second}^'), first)
        self.assertEqual(self.git('--git-dir', self.remote, 'show', f'{second}:lo6rs.svg'), 'second snapshot')
        self.git('-C', self.source, 'commit', '--allow-empty', '-m', 'New main')
        self.git('-C', self.source, 'push', 'origin', 'main')
        (self.output / 'lo6rs.svg').write_text('stale snapshot\n')
        self.assertEqual(self.publish().returncode, 0)
        self.assertEqual(self.branch_head(), second)

    def test_unrelated_branch_is_not_overwritten(self):
        self.git('-C', self.source, 'push', 'origin', 'HEAD:refs/heads/coverage-publication')
        result = self.publish()
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('Unexpected coverage publication path', result.stderr)
        self.assertEqual(self.branch_head(), self.revision)

    def test_missing_snapshot_does_not_create_branch(self):
        (self.output / 'ilcpl.svg').unlink()
        self.assertNotEqual(self.publish().returncode, 0)
        self.assertEqual(self.git('--git-dir', self.remote, 'branch', '--list', 'coverage-publication'), '')


if __name__ == '__main__':
    unittest.main()
