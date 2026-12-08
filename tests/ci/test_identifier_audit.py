import contextlib
import importlib.util
import io
import json
import os
import csv
from pathlib import Path
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/audit-type-markers.py"
SPEC = importlib.util.spec_from_file_location("identifier_audit", SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class IdentifierRules(unittest.TestCase):
    def test_type_categories(self):
        for kind, spelling, reference, marker in (
            (3, "const bool", False, "bool"), (3, "bool", True, "bool"),
            (101, "bool *", False, "ptr"), (101, "bool *", True, ""),
            (117, "int C::*", False, "ptr"), (101, "bool (*)(int)", False, "ptr"),
            (105, "std::shared_ptr<bool>", False, "ptr"),
            (105, "std::weak_ptr<CObject>", False, "ptr"),
            (105, "const std::unique_ptr<CObject>", False, "ptr"),
            (105, "std::shared_ptr<CObject>", True, ""),
            (105, "std::vector<bool>", False, ""),
            (105, "std::optional<bool>", False, ""),
            (105, "std::function<bool()>", False, ""),
        ):
            with self.subTest(spelling=spelling, reference=reference):
                self.assertEqual(MODULE.type_marker(kind, spelling, reference), marker)

    def test_local_names(self):
        for name, marker in (("source_ptr", "ptr"), ("is_valid_bool", "bool"),
                             ("ordinary_value", "")):
            self.assertTrue(MODULE.conforms(name, "local", marker))
        for name, marker in (("pSource", "ptr"), ("source", "ptr"),
                             ("flag_bool_ptr", "ptr"), ("flag_ptr_bool", "bool"),
                             ("isValid", "bool"), ("is_valid", "bool")):
            self.assertFalse(MODULE.conforms(name, "local", marker))

    def test_short_variable_names(self):
        for marker, prefix in (("ptr", "p"), ("bool", "b")):
            for base in ("x", "id", "src", "x_2", "a_bc", "flag", "v123", "a_12", "a1_b"):
                with self.subTest(marker=marker, base=base):
                    self.assertTrue(MODULE.conforms(base, "local", marker))
                    self.assertFalse(MODULE.conforms(base + "_" + marker, "local", marker))
            for base in ("a_bcd", "abcd2", "v1234", "a_123", "value"):
                self.assertFalse(MODULE.conforms(base, "local", marker))
                self.assertTrue(MODULE.conforms(base + "_" + marker, "local", marker))
            for scope, scope_prefix in (("field", "m_"), ("static", "sm_"), ("global", "g_")):
                for base in ("x", "id", "src", "v2", "aBc", "flag", "v123", "aBc2"):
                    self.assertTrue(MODULE.conforms(scope_prefix + base, scope, marker))
                    self.assertFalse(MODULE.conforms(scope_prefix + prefix + base[0].upper() + base[1:], scope, marker))
                    self.assertFalse(MODULE.conforms(base, scope, marker))
                    other_prefix = "b" if prefix == "p" else "p"
                    self.assertFalse(MODULE.conforms(scope_prefix + other_prefix + base[0].upper() + base[1:], scope, marker))
                for base in ("aBcd2", "abcd2", "v1234", "value"):
                    self.assertFalse(MODULE.conforms(scope_prefix + base, scope, marker))
                    self.assertTrue(MODULE.conforms(scope_prefix + prefix + base[0].upper() + base[1:], scope, marker))
            self.assertFalse(MODULE.conforms("", "local", marker))
            self.assertFalse(MODULE.conforms("x_", "local", marker))
            self.assertFalse(MODULE.conforms("a__b", "local", marker))
            self.assertFalse(MODULE.conforms("X", "local", marker))
            self.assertFalse(MODULE.conforms("3abc", "local", marker))
            self.assertFalse(MODULE.conforms("3abc_" + marker, "local", marker))

    def test_scope_and_constant_rules(self):
        for scope, prefix in (("field", "m_"), ("static", "sm_"), ("global", "g_")):
            self.assertTrue(MODULE.conforms(prefix + "objectCount", scope))
            self.assertTrue(MODULE.conforms(prefix + "pObject", scope, "ptr"))
            self.assertTrue(MODULE.conforms(prefix + "bEnabled", scope, "bool"))
            self.assertFalse(MODULE.conforms(prefix + "pbFlag", scope, "ptr"))
            self.assertFalse(MODULE.conforms(prefix + "enabled", scope, "bool"))
            self.assertTrue(MODULE.conforms("DEFAULT_ENABLED", scope, "bool", True))
            self.assertFalse(MODULE.conforms("default_enabled", scope, "bool", True))
        self.assertTrue(MODULE.conforms("DEFAULT_ENABLED", "local", "bool", True))
        self.assertFalse(MODULE.conforms("default_enabled_bool", "local", "bool", True))

    def test_functions_and_aliases(self):
        self.assertTrue(MODULE.conforms("isValid", "method", "bool"))
        self.assertTrue(MODULE.conforms("is_valid", "free_function", "bool"))
        self.assertFalse(MODULE.conforms("is_valid", "method"))
        self.assertFalse(MODULE.conforms("isValid", "free_function"))
        self.assertTrue(MODULE.conforms("TypeAlias", "alias"))
        self.assertFalse(MODULE.conforms("type_alias", "alias"))

    def test_reviewed_exceptions_are_exact(self):
        self.assertTrue(MODULE.reviewed_exception(
            "include/lo6rs/memory.hpp", "CAllocator", "value_type", "alias"))
        self.assertTrue(MODULE.reviewed_exception(
            "tests/catalogs.cpp", "COwner", "on_m_model_changing", "method"))
        self.assertFalse(MODULE.reviewed_exception(
            "include/lo6rs/memory.hpp", "COther", "value_type", "alias"))
        self.assertFalse(MODULE.reviewed_exception(
            "tests/another.cpp", "COwner", "on_m_model_changing", "method"))
        self.assertFalse(MODULE.reviewed_exception(
            "include/lo6rs/memory.hpp", "CAllocator", "value_type", "field"))

    def test_compile_arguments(self):
        command = {"directory": "/tmp", "file": "demo.cpp",
                   "arguments": ["clang++", "-Iinclude", "-DTEST=1", "-MD", "-MF", "a.d",
                                 "-MT", "a.o", "-c", "demo.cpp", "-o", "a.o"]}
        self.assertEqual(MODULE.compiler_args(command, Path("/tmp/demo.cpp"), "/resource"),
                         ["-Iinclude", "-DTEST=1", "-resource-dir=/resource"])
        command["arguments"] = ["clang++", "-o"]
        with self.assertRaises(ValueError):
            MODULE.compiler_args(command, Path("/tmp/demo.cpp"))

    def test_bad_library_is_incomplete(self):
        with tempfile.TemporaryDirectory() as directory:
            db = Path(directory) / "compile_commands.json"
            db.write_text(json.dumps([]))
            with contextlib.redirect_stderr(io.StringIO()) as errors:
                self.assertEqual(MODULE.main(["--compile-commands", str(db), "--libclang",
                                              str(Path(directory) / "missing.so")]), 2)
            self.assertIn("Identifier audit failed", errors.getvalue())

    @unittest.skipUnless(os.environ.get("LIBCLANG_PATH"), "optional libclang integration")
    def test_real_compiler_diagnostics_and_incomplete_parse(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "sample.cpp"
            db = root / "compile_commands.json"
            source.write_text("""static int* g_pActive;
int* invalid_global;
int freeFunction() { return 0; }
struct CProbe {
    bool ready;
    bool m_ok;
    bool m_bYes;
    int* m_id;
    int* m_pSrc;
    bool* m_pFlag;
    bool m_bReady;
    int* m_v123;
    int* m_pV123;
    int* m_pV1234;
    static constexpr bool DEFAULT_ENABLED = true;
    template<class T> CProbe(T value) { (void)value; }
};
void sample(bool& condition, int* raw, int* long_name) {
    auto* id = raw;
    auto* src_ptr = raw;
    bool ok = condition;
    bool yes_bool = condition;
    (void)id; (void)src_ptr; (void)ok; (void)yes_bool; (void)long_name;
    bool valid_bool = condition;
    auto* item_ptr = raw;
    auto* a_12 = raw;
    auto* a_123_ptr = raw;
    auto* v123_ptr = raw;
    (void)a_12; (void)a_123_ptr; (void)v123_ptr;
    constexpr bool
        multiline_constant = true;
    constexpr bool local_constant = true; bool ordinary_bool = false;
    (void)valid_bool; (void)item_ptr; (void)local_constant; (void)ordinary_bool;
    (void)multiline_constant;
    constexpr int FIRST = 1, SECOND = 2;
    int ordinary = [] { constexpr int INSIDE = 1; return INSIDE; }(), other = 2;
    (void)FIRST; (void)SECOND; (void)ordinary; (void)other;
}
""")
            db.write_text(json.dumps([{"directory": directory, "file": str(source),
                                      "arguments": ["clang++", "-std=c++20", "-c", str(source)]}]))
            args = ["--compile-commands", str(db), "--root", directory,
                    "--libclang", os.environ["LIBCLANG_PATH"], "--fail-on-findings"]
            with contextlib.redirect_stdout(io.StringIO()) as output, contextlib.redirect_stderr(io.StringIO()):
                self.assertEqual(MODULE.main(args), 1)
            self.assertEqual({r["identifier"] for r in csv.DictReader(io.StringIO(output.getvalue()), delimiter="\t")},
                             {"ready", "condition", "long_name", "src_ptr", "yes_bool", "m_bYes", "m_pSrc", "m_pFlag", "m_pV123", "item_ptr", "v123_ptr", "local_constant", "multiline_constant", "invalid_global", "freeFunction"})
            source.write_text("this is not valid C++;\n")
            with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()) as errors:
                self.assertEqual(MODULE.main(args), 2)
            self.assertIn("INCOMPLETE", errors.getvalue())


    @unittest.skipUnless(os.environ.get("LIBCLANG_PATH"), "optional libclang integration")
    def test_reviewed_exceptions_can_be_included(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            source = root / "include/lo6rs/memory.hpp"
            source.parent.mkdir(parents=True)
            source.write_text("struct CAllocator { using value_type = int; };\n"
                              "struct COther { using value_type = int; };\n")
            db = root / "compile_commands.json"
            db.write_text(json.dumps([{"directory": directory, "file": str(source),
                                      "arguments": ["clang++", "-std=c++20", "-x", "c++", "-c", str(source)]}]))
            args = ["--compile-commands", str(db), "--root", directory,
                    "--libclang", os.environ["LIBCLANG_PATH"]]
            for include, expected in (([], {"COther"}),
                                      (["--include-exceptions"], {"CAllocator", "COther"})):
                with contextlib.redirect_stdout(io.StringIO()) as output, contextlib.redirect_stderr(io.StringIO()):
                    self.assertEqual(MODULE.main(args + include), 0)
                rows = csv.DictReader(io.StringIO(output.getvalue()), delimiter="\t")
                self.assertEqual({r["enclosing_declaration"] for r in rows}, expected)


if __name__ == "__main__":
    unittest.main()
