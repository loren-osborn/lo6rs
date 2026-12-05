"""Exercise CI's ILCPL test-inventory and execution guard."""
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

SCRIPT = Path(__file__).resolve().parents[2] / 'tools/scripts/check-ilcpl-tests.py'
spec = importlib.util.spec_from_file_location('guard', SCRIPT)
guard = importlib.util.module_from_spec(spec)
spec.loader.exec_module(guard)


class InventoryTests(unittest.TestCase):
    def setUp(self):
        self.names = guard.required_tests(False)
        self.inventory = {'tests': [{'name': name} for name in sorted(self.names)]}
        self.results = ET.Element('testsuite')
        for name in self.names:
            ET.SubElement(self.results, 'testcase', name=name, status='run')

    def test_core(self):
        self.assertEqual(guard.check(self.inventory, self.results, False), [])

    def test_node_required(self):
        self.assertIn('ilcpl.node_contract', guard.check(self.inventory, None, True)[0])
        for name in guard.NODE:
            self.inventory['tests'].append({'name': name})
            ET.SubElement(self.results, 'testcase', name=name)
        self.assertEqual(guard.check(self.inventory, self.results, True), [])
        self.assertTrue(guard.check(self.inventory, self.results, False))

    def test_missing_and_duplicate(self):
        self.inventory['tests'].remove({'name': 'ilcpl.native_ownership_no_runtime'})
        self.inventory['tests'].append({'name': 'ilcpl.project_smoke'})
        errors = guard.check(self.inventory, None, False)
        self.assertIn('ilcpl.native_ownership_no_runtime', errors[0])
        self.assertIn('ilcpl.project_smoke', errors[1])

    def test_install_contract_required(self):
        self.inventory['tests'].remove({'name': 'ilcpl.install_contract'})
        self.assertIn('ilcpl.install_contract', guard.check(self.inventory, None, False)[0])

    def test_missing_result(self):
        self.results.remove(self.results[0])
        self.assertTrue(guard.check(self.inventory, self.results, False))

    def test_unexpected_and_duplicate_result(self):
        ET.SubElement(self.results, 'testcase', name='ilcpl.project_smoke')
        ET.SubElement(self.results, 'testcase', name='ilcpl.unregistered')
        self.assertEqual(len(guard.check(self.inventory, self.results, False)), 2)

    def test_skipped_failed_disabled(self):
        for tag in ('skipped', 'failure', 'error'):
            with self.subTest(tag=tag):
                child = ET.SubElement(self.results[0], tag)
                self.assertTrue(guard.check(self.inventory, self.results, False))
                self.results[0].remove(child)
        self.results[0].set('status', 'disabled')
        self.assertTrue(guard.check(self.inventory, self.results, False))

    def test_new_test_also_requires_result(self):
        self.inventory['tests'].append({'name': 'ilcpl.future'})
        self.assertTrue(guard.check(self.inventory, self.results, False))
        ET.SubElement(self.results, 'testcase', name='ilcpl.future')
        self.assertEqual(guard.check(self.inventory, self.results, False), [])

    def test_cli(self):
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / 'inventory.json'
            path.write_text(json.dumps(self.inventory))
            result = subprocess.run([sys.executable, str(SCRIPT), str(path)], capture_output=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            path.write_text('not JSON')
            result = subprocess.run([sys.executable, str(SCRIPT), str(path)], capture_output=True)
            self.assertEqual(result.returncode, 1)


if __name__ == '__main__':
    unittest.main()
