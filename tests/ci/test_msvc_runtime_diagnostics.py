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
        self.cache = self.build / "CMakeCache.txt"
        self.cache.write_text(
            "CMAKE_GENERATOR:INTERNAL=Visual Studio 17 2022\n"
            "CMAKE_GENERATOR_PLATFORM:INTERNAL=x64\n"
            "CMAKE_GENERATOR_TOOLSET:INTERNAL=\n"
            "CMAKE_GENERATOR_INSTANCE:INTERNAL=\n", encoding="utf-8")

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

    def test_select_failed_debug_contracts(self):
        self.junit('<testcase name="memory.catalog_failure"><failure/></testcase>'
                   '<testcase name="memory.editor_failure"><error/></testcase>'
                   '<testcase name="memory.owned_value_failure"><skipped/></testcase>'
                   '<testcase name="lo6rs_alife_cooperative_acceptance"><failure/></testcase>')
        self.assertEqual(diagnostics.failed_debug_tests(self.build / "ctest.xml"),
                         ["lo6rs_alife_cooperative_acceptance", "memory.catalog_failure",
                          "memory.editor_failure"])

    def test_debug_contracts_rerun_without_rebuilding(self):
        self.junit('<testcase name="memory.editor_failure"><failure/></testcase>')
        with patch.object(diagnostics.subprocess, "Popen") as popen, \
             patch.object(diagnostics, "find_debugger", return_value=None):
            process = popen.return_value.__enter__.return_value
            process.communicate.return_value = ("test output\n", None)
            process.returncode = 3
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
            popen.assert_called_once()
            self.assertEqual(popen.call_args.args[0],
                             [str(self.build / "Debug" / "lo6rs_memory_failure_sweeps.exe"),
                              "editor_failure"])
        self.assertIn("0x00000003", self.log.getvalue())
        self.assertIn("debugger not found", self.log.getvalue())

    def test_debugger_retry_preserves_original_failure(self):
        self.junit('<testcase name="lo6rs_alife_cooperative_acceptance"><failure/></testcase>')
        debugger = self.root / "cdb.exe"
        with patch.object(diagnostics.subprocess, "Popen") as popen, \
             patch.object(diagnostics, "find_debugger", return_value=debugger):
            process = popen.return_value.__enter__.return_value
            process.communicate.return_value = ("test output\n", None)
            type(process).returncode = PropertyMock(side_effect=[0xC00000FD, 0])
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
            self.assertEqual(popen.call_count, 2)
            command = popen.call_args.args[0]
            self.assertEqual(command[0], str(debugger))
            self.assertEqual(command[-1], "cooperative-self-test")
        self.assertIn("0xc00000fd", self.log.getvalue())

    def test_missing_junit_is_reported(self):
        self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
        self.assertIn("Diagnostic could not complete", self.log.getvalue())

    def test_full_windows_status(self):
        self.assertIn("0xc0000374", diagnostics.windows_status(-1073740940))
        self.assertIn("0xc0000374", diagnostics.windows_status(0xC0000374))
        self.assertEqual(diagnostics.windows_status(0), "0 (0x00000000)")

    def test_configure_preserves_core_profile_and_disables_incompatible_flags(self):
        args = diagnostics.asan_configure(self.root, self.build / "asan", self.build)
        self.assertIn("-DLO6RS_WITH_DUKTAPE=OFF", args)
        self.assertIn("-DCMAKE_EXE_LINKER_FLAGS_DEBUG=/DEBUG /INCREMENTAL:NO", args)
        self.assertIn("-DCMAKE_CXX_FLAGS_DEBUG=/Od /Ob0 /Zi", args)
        self.assertTrue(any("/fsanitize=address" in arg for arg in args))
        self.assertTrue(any("/EHsc" in arg for arg in args))
        self.assertTrue(any("/GR" in arg for arg in args))
        self.assertFalse(any("/RTC" in arg for arg in args))

    def test_configure_uses_primary_visual_studio_selection(self):
        self.cache.write_text(
            "# comment\n// documentation\n"
            "CMAKE_GENERATOR:INTERNAL=Visual Studio 18 2026\n"
            "CMAKE_GENERATOR_PLATFORM:INTERNAL=x64,version=10.0.26100.0\n"
            "CMAKE_GENERATOR_TOOLSET:INTERNAL=v145,host=x64\n"
            "CMAKE_GENERATOR_INSTANCE:INTERNAL=C:/Program Files/Microsoft Visual Studio/18/Enterprise\n",
            encoding="utf-8")
        args = diagnostics.asan_configure(self.root, self.build / "asan", self.build)
        self.assertEqual(args[args.index("-G") + 1], "Visual Studio 18 2026")
        self.assertEqual(args[args.index("-A") + 1], "x64,version=10.0.26100.0")
        self.assertEqual(args[args.index("-T") + 1], "v145,host=x64")
        self.assertIn("-DCMAKE_GENERATOR_INSTANCE=C:/Program Files/Microsoft Visual Studio/18/Enterprise", args)

    def test_empty_optional_generator_settings_are_not_forwarded(self):
        args = diagnostics.asan_configure(self.root, self.build / "asan", self.build)
        self.assertEqual(args[args.index("-G") + 1], "Visual Studio 17 2022")
        self.assertEqual(args[args.index("-A") + 1], "x64")
        self.assertNotIn("-T", args)
        self.assertFalse(any(arg.startswith("-DCMAKE_GENERATOR_INSTANCE=") for arg in args))

    def test_missing_or_unsupported_generator_is_rejected(self):
        for content in ("", "CMAKE_GENERATOR:INTERNAL=Ninja\n"):
            with self.subTest(content=content):
                self.cache.write_text(content, encoding="utf-8")
                with self.assertRaisesRegex(RuntimeError, "Visual Studio generator"):
                    diagnostics.asan_configure(self.root, self.build / "asan", self.build)
        self.cache.unlink()
        with self.assertRaises(OSError):
            diagnostics.asan_configure(self.root, self.build / "asan", self.build)

    def test_missing_cache_is_reported_after_original_retry(self):
        self.junit(f'<testcase name="{diagnostics.RUNTIME_TESTS[0]}"><failure/></testcase>')
        self.cache.unlink()
        with patch.object(diagnostics.subprocess, "Popen") as popen:
            process = popen.return_value.__enter__.return_value
            process.communicate.return_value = ("retry output\n", None)
            process.returncode = 1
            self.assertEqual(diagnostics.diagnose(self.root, self.build, "Debug", self.log), 1)
            popen.assert_called_once()
        self.assertIn("CMakeCache.txt", self.log.getvalue())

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
