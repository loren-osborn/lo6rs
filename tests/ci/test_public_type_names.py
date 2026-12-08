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

    def test_aligned_and_attributed_classes(self):
        source = ('struct alignas(128) Aligned {};\n'
                  'struct [[deprecated]] alignas(alignof(int)) CAligned {};\n'
                  'class alignas(16) Missing final : public CBase {};')
        self.assertEqual(MODULE.violations(source), [(1, 'Aligned'), (3, 'Missing')])

    def test_generated_unknown_type_names(self):
        source = ('LO6RS_DEFINE_UNKNOWN_OBJECT(CBase, Placeholder, "Unknown")\n'
                  'LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CBase, CPlaceholder, "Old", "Unknown")')
        self.assertEqual(MODULE.generated_type_violations(source), [(1, 'Placeholder')])

    def test_template_and_enum_names(self):
        source = ('template<class T, class U> struct CPair {};\n'
                  'enum class Mode { GOOD };\n'
                  'template<class T> struct Missing<T> {};\n'
                  'template<class T> struct CBox<T> {};\n'
                  'void f(class External*);')
        self.assertEqual(MODULE.violations(source), [(3, 'Missing')])

    def test_scoped_enum_type_and_value_names(self):
        source = ("enum class mode { GOOD, bad = 2, BadAlias = bad };\n"
                  "enum struct Another : unsigned { OK = 1, TWO = (1 << 1) };\n"
                  "enum class Forward : int;\n"
                  "enum class Wrong { good [[deprecated]], OTHER };\n")
        self.assertEqual(MODULE.enum_violations(source),
                         [(1, 'mode', 'PascalCase'), (1, 'bad', 'UPPER_SNAKE_CASE'),
                          (1, 'BadAlias', 'UPPER_SNAKE_CASE'),
                          (4, 'good', 'UPPER_SNAKE_CASE')])

    def test_enum_nested_initializers_and_macros(self):
        source = ('// enum class Ignore { bad };\n'
                  '#define EXAMPLE enum class Ignore { bad };\n'
                  'enum class Good { FIRST = make(1, 2), SECOND = Holder{1, 2}.value,\n'
                  '  THIRD = foo<A, B, C>(), bad = 4 };\n'
                  'enum class Comparison { GOOD = (1 < 2), bad };\n')
        self.assertEqual(MODULE.enum_violations(source),
                         [(4, 'bad', 'UPPER_SNAKE_CASE'),
                          (5, 'bad', 'UPPER_SNAKE_CASE')])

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
                ('embedded/ilcpl/include/ilcpl/types.hpp', 'struct CItem {};'),
            ):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
            result = subprocess.run([sys.executable, '-B', '-S', str(SCRIPT), '--root', temp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            (root / 'embedded/ilcpl/include/ilcpl/types.hpp').write_text('class any {};')
            result = subprocess.run([sys.executable, '-B', '-S', str(SCRIPT), '--root', temp],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 1)
            self.assertIn('embedded/ilcpl/include/ilcpl/types.hpp:1: any', result.stderr)

    def test_macro_names_and_compatibility_exceptions(self):
        source = ('// #define CHECK(x) x\n'
                  '#define CHECK(x) x\n'
                  '#define LO6RS_TEST_CHECK(x) x\n'
                  '#define DEFINE_EACH_METHOD_FOR_LO6RS(X) X\n'
                  '#define LO6RS_DETAIL_RUNTIME_METHOD_required(X) X\n')
        self.assertEqual(MODULE.macro_violations(source, 'tests/sample.cpp'),
                         [(2, 'CHECK'), (5, 'LO6RS_DETAIL_RUNTIME_METHOD_required')])
        self.assertEqual(MODULE.macro_violations(source, 'include/lo6rs/reflection/macros.hpp'),
                         [(2, 'CHECK')])

    def test_handwritten_documentation_and_generated_exclusion(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            for name, content in (
                ('include/lo6rs/types.hpp', 'class CThing {};'),
                ('embedded/ilcpl/include/ilcpl/types.hpp', 'class CThing {};'),
                ('README.md', 'Prose: class Old;\n```cpp\nclass Old {};\n```\n'),
                ('docs/example.md', '```text\nclass Old;\n```\n```c++\nenum class Mode { bad };\n```\n'),
                ('embedded/ilcpl/docs/example.md', '```cpp\nLO6RS_DEFINE_UNKNOWN_OBJECT(CBase, Old, "Old")\n```\n'),
                ('docs/api/generated.md', '```cpp\nclass Old;\n```\n'),
                ('docs/notes-local/archive.md', '```cpp\nclass Old;\n```\n'),
                ('docs/notes-local/originals/example.md', '```cpp\nclass Old;\n```\n'),
                ('embedded/ilcpl/docs/api/generated.md', '```cpp\nclass Old;\n```\n'),
            ):
                path = root / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content)
            self.assertEqual(sorted(MODULE.check(root)), sorted([
                'README.md:3: Old must use C + PascalCase',
                'docs/example.md:5: bad must use UPPER_SNAKE_CASE',
                'embedded/ilcpl/docs/example.md:2: Old must use C + PascalCase',
            ]))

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
