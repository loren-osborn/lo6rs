"""Exercise the bounded MSVC Release build-job selection policy."""
import importlib.util
from pathlib import Path
import subprocess
import sys
import unittest

SCRIPT = Path(__file__).resolve().parents[2] / 'tools/scripts/select-build-jobs.py'
spec = importlib.util.spec_from_file_location('jobs', SCRIPT)
jobs = importlib.util.module_from_spec(spec)
spec.loader.exec_module(jobs)


class BuildJobsTests(unittest.TestCase):
    def test_conservative_boundary(self):
        threshold = jobs.MIN_AVAILABLE_KIB
        for processors, available, expected in (
            (1, 0, 2), (2, threshold, 2), (3, threshold, 2),
            (4, threshold - 1, 2), (4, threshold, 3),
            (128, threshold * 100, 3),
        ):
            with self.subTest(processors=processors, available=available):
                self.assertEqual(jobs.select_jobs(processors, available), expected)

    def test_invalid_snapshot(self):
        for processors, available in ((0, 0), (-1, 123), (4, -1)):
            with self.subTest(processors=processors, available=available):
                with self.assertRaises(ValueError):
                    jobs.select_jobs(processors, available)

    def test_cli(self):
        command = [sys.executable, '-B', '-S', str(SCRIPT)]
        valid = subprocess.run(command + ['--processors', '4', '--available-kib',
                               str(jobs.MIN_AVAILABLE_KIB)], capture_output=True, text=True)
        self.assertEqual(valid.returncode, 0, valid.stderr)
        self.assertEqual(valid.stdout.strip(), '3')
        for arguments in ([], ['--processors', 'x', '--available-kib', '1'],
                          ['--processors', '4', '--available-kib', '-1']):
            with self.subTest(arguments=arguments):
                invalid = subprocess.run(command + arguments, capture_output=True, text=True)
                self.assertNotEqual(invalid.returncode, 0)
                self.assertEqual(invalid.stdout, '')


if __name__ == '__main__':
    unittest.main()
