"""Check successful, divergent and missing style policy pairs."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/check-style-sync.py"


class StyleSyncTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        for name in ("docs/development/coding-style.md", "embedded/ilcpl/docs/coding-style.md",
                     ".clang-tidy", "embedded/ilcpl/.clang-tidy"):
            path = self.root / name
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"shared policy\n")

    def check(self, expected, message=""):
        result = subprocess.run([sys.executable, "-B", "-S", str(SCRIPT), "--root",
                                 str(self.root)], capture_output=True, text=True)
        self.assertEqual(expected, result.returncode, result.stderr)
        self.assertIn(message, result.stderr)

    def test_repository_discretionary_suffix_policy(self):
        config = (SCRIPT.parents[2] / ".clang-tidy").read_text()
        for category in ("PointerParameter", "ConstantPointerParameter",
                         "LocalPointer", "LocalConstantPointer"):
            option = "readability-identifier-naming." + category
            self.assertNotIn(option + "Suffix:", config)
            self.assertNotIn(option + "IgnoredRegexp:", config)
            self.assertNotIn(option + "Prefix:", config)

    def test_matching(self):
        self.check(0)

    def test_divergent_document(self):
        (self.root / "embedded/ilcpl/docs/coding-style.md").write_bytes(b"different\n")
        self.check(1, "docs/development/coding-style.md")

    def test_divergent_configuration(self):
        (self.root / "embedded/ilcpl/.clang-tidy").write_bytes(b"different\n")
        self.check(1, ".clang-tidy")

    def test_missing(self):
        (self.root / "embedded/ilcpl/.clang-tidy").unlink()
        self.check(1, "Cannot read style policy pair")


if __name__ == "__main__":
    unittest.main()
