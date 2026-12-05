"""Regression tests for the deliberately narrow public-header naming guard."""
import importlib.util
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[2] / 'tools/scripts/check-public-type-names.py'
SPEC = importlib.util.spec_from_file_location('public_type_names', SCRIPT)
MODULE = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(MODULE)


class NamingGuardTests(unittest.TestCase):
    def test_final_and_inherited_types(self):
        self.assertEqual(MODULE.violations('class Missing final : public CBase {};\n'
                                           'struct CGood {};\nunion Wrong;'),
                         [(1, 'Missing'), (3, 'Wrong')])

    def test_template_and_enum_names(self):
        source = ('template<class T, class U> struct CPair {};\n'
                  'enum class Mode { GOOD };\n'
                  'template<class T> struct Missing<T> {};\n'
                  'template<class T> struct CBox<T> {};\n'
                  'void f(class External*);')
        self.assertEqual(MODULE.violations(source), [(3, 'Missing')])

    def test_comments_strings_macros_and_digit_separators(self):
        source = ('// class Ignore {};\n'
                  '/* struct Ignore; */\n'
                  'const char* s = R"tag(class Fake {})tag";\n'
                  'const char* t = "struct Fake {};";\n'
                  '#define DECLARE(X) \\\n'
                  '    class X {};\n'
                  "constexpr int LIMIT = 1'000;\n"
                  'struct Real {};')
        self.assertEqual(MODULE.violations(source), [(8, 'Real')])

    def test_attributes_multiline_and_qualified_names(self):
        source = ('struct [[deprecated]] Missing\n: CBase {};\n'
                  'class CThing [[deprecated]];\n'
                  'friend class external::Type;\n'
                  'union CStorage {};')
        self.assertEqual(MODULE.violations(source), [(1, 'Missing')])

    def test_exact_compatibility_exception_and_cli(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, content in (
                ('include/lo6rs/memory/any.hpp', 'class any; class any {};'),
                ('ILCPL/include/ilcpl/types.hpp', 'struct CItem {};'),
            ):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
            result = subprocess.run([sys.executable, '-B', '-S', str(SCRIPT), '--root', temp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            (root / 'ILCPL/include/ilcpl/types.hpp').write_text('class any {};')
            result = subprocess.run([sys.executable, '-B', '-S', str(SCRIPT), '--root', temp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn('ILCPL/include/ilcpl/types.hpp:1: any', result.stderr)

    def test_missing_or_empty_header_tree(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            (root / 'include/lo6rs').mkdir(parents=True)
            errors = MODULE.check(root)
            self.assertEqual(len(errors), 2)
            self.assertIn('No public headers', errors[0])
            self.assertIn('Missing public header', errors[1])


if __name__ == '__main__':
    unittest.main()
