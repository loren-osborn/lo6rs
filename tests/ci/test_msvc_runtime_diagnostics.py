"""Check diagnostic selection and failure propagation without Windows or MSVC."""
import importlib.util
import io
import subprocess
from pathlib import Path
import tempfile
import unittest
from unittest.mock import PropertyMock, patch

SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/diagnose-msvc-runtime.py"
spec = importlib.util.spec_from_file_location("msvc_diagnostics", SCRIPT)
diagnostics = importlib.util.module_from_spec(spec)
spec.loader.exec_module(diagnostics)


class DiagnosticTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.build = self.root / "build" / "ci"
        self.build.mkdir(parents=True)
        self.log = io.StringIO()

    def junit(self, entries):
        (self.build / "ctest.xml").write_text(
            "<testsuites><testsuite>" + entries + "</testsuite></testsuites>",
            encoding="utf-8")

    def test_select_only_failed_runtime_contracts(self):
        dispatch, values = diagnostics.RUNTIME_TESTS
        self.junit(f'<testcase name="{dispatch}"><failure/></testcase>'
                   f'<testcase name="{values}"><skipped/></testcase>'
                   '<testcase name="other"><failure/></testcase>')
        self.assertEqual(diagnostics.failed_runtime_tests(self.build / "ctest.xml"), [dispatch])
        self.junit(f'<testcase name="{values}"><error/></testcase>'
                   f'<testcase name="{dispatch}"/>')
        self.assertEqual(diagnostics.failed_runtime_tests(self.build / "ctest.xml"), [values])

    def test_native_probe_failure_selects_runtime_values_target(self):
        self.junit(f'<testcase name="{diagnostics.NATIVE_PROBE}"><failure/></testcase>')
        self.assertEqual(diagnostics.failed_runtime_tests(self.build / "ctest.xml"),
                         [diagnostics.RUNTIME_TESTS[1]])

    def test_no_runtime_failure_does_not_launch_process(self):
        self.junit('<testcase name="other"><failure/></testcase>')
        with patch.object(diagnostics.subprocess, "Popen") as popen:
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Release", self.log), 0)
            popen.assert_not_called()

    def test_missing_junit_is_reported(self):
        self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
        self.assertIn("Diagnostic could not complete", self.log.getvalue())

    def test_full_windows_status(self):
        self.assertIn("0xc0000374", diagnostics.windows_status(-1073740940))
        self.assertIn("0xc0000374", diagnostics.windows_status(0xC0000374))
        self.assertEqual(diagnostics.windows_status(0), "0 (0x00000000)")

    def test_configure_preserves_core_profile_and_disables_incompatible_flags(self):
        args = diagnostics.asan_configure(self.root, self.build)
        self.assertIn("-DLO6RS_WITH_DUKTAPE=OFF", args)
        self.assertIn("-DCMAKE_EXE_LINKER_FLAGS_DEBUG=/DEBUG /INCREMENTAL:NO", args)
        self.assertIn("-DCMAKE_CXX_FLAGS_DEBUG=/Od /Ob0 /Zi", args)
        self.assertTrue(any("/fsanitize=address" in arg for arg in args))
        self.assertTrue(any("/EHsc" in arg for arg in args))
        self.assertTrue(any("/GR" in arg for arg in args))
        self.assertFalse(any("/RTC" in arg for arg in args))

    def test_compiler_directory_from_generated_configuration(self):
        folder = self.build / "CMakeFiles" / "3.31.6"
        folder.mkdir(parents=True)
        (folder / "CMakeCXXCompiler.cmake").write_text(
            'set(CMAKE_CXX_COMPILER "C:/Program Files/VC/bin/cl.exe")\n', encoding="utf-8")
        self.assertEqual(diagnostics.compiler_directory(self.build), Path("C:/Program Files/VC/bin"))

    def test_instrumented_failure_is_reported_even_if_original_retry_passes(self):
        name = diagnostics.RUNTIME_TESTS[1]
        self.junit(f'<testcase name="{name}"><failure/></testcase>')
        with patch.object(diagnostics.subprocess, "Popen") as popen, \
             patch.object(diagnostics, "compiler_directory", return_value=self.root / "compiler"):
            process = popen.return_value.__enter__.return_value
            process.stdout = ["diagnostic output\n"]
            process.wait.side_effect = [0, 0]
            process.communicate.return_value = ("diagnostic output\n", None)
            type(process).returncode = PropertyMock(side_effect=[0, 0, 0, 0xC0000374])
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Release", self.log), 1)
            self.assertEqual(popen.call_count, 6)
            self.assertIn(name, popen.call_args_list[3].args[0])
            self.assertIn("--native-probe", popen.call_args_list[0].args[0])
            self.assertIn("--native-probe", popen.call_args_list[4].args[0])
            self.assertIn(str(self.root / "compiler"), popen.call_args.kwargs["env"]["PATH"])
        self.assertIn("0xc0000374", self.log.getvalue())

    def test_failed_diagnostic_build_does_not_look_successful(self):
        name = diagnostics.RUNTIME_TESTS[0]
        self.junit(f'<testcase name="{name}"><failure/></testcase>')
        with patch.object(diagnostics.subprocess, "Popen") as popen:
            process = popen.return_value.__enter__.return_value
            process.stdout = ["diagnostic output\n"]
            process.wait.return_value = 1
            process.communicate.return_value = ("diagnostic output\n", None)
            process.returncode = 0xC0000374
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Release", self.log), 1)
            self.assertEqual(popen.call_count, 2)
        self.assertIn("0xc0000374", self.log.getvalue())
        self.assertIn("diagnostic output", self.log.getvalue())

    def test_hung_diagnostic_is_killed_and_output_preserved(self):
        name = diagnostics.RUNTIME_TESTS[0]
        self.junit(f'<testcase name="{name}"><failure/></testcase>')
        with patch.object(diagnostics.subprocess, "Popen") as popen:
            process = popen.return_value.__enter__.return_value
            process.communicate.side_effect = [
                subprocess.TimeoutExpired("test", 60), ("last checkpoint\n", None)]
            process.stdout = ["configuration failed\n"]
            process.wait.return_value = 1
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
            process.kill.assert_called_once()
            self.assertEqual(popen.call_count, 2)
        self.assertIn("last checkpoint", self.log.getvalue())
        self.assertIn("timed out after 60 seconds", self.log.getvalue())


if __name__ == "__main__":
    unittest.main()
