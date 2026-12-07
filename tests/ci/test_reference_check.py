"""Exercise the real generated-reference freshness check in an isolated checkout."""
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/check-reference.py"


class ReferenceCheckTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.env = {key: value for key, value in os.environ.items() if not key.startswith("GIT_")}
        self.env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull)
        self.git("init", "-q")
        self.git("config", "user.name", "CI fixture")
        self.git("config", "user.email", "ci@example.invalid")
        self.git("config", "core.autocrlf", "false")
        self.api = self.root / "docs/api"
        self.api.mkdir(parents=True)
        self.page = self.api / "README.md"
        self.page.write_text("original\n", encoding="utf-8")
        (self.root / ".gitignore").write_text("*.ignored\n", encoding="utf-8")
        self.git("add", ".")
        self.git("commit", "-qm", "fixture")

    def git(self, *args):
        return subprocess.run(["git", *args], cwd=self.root, env=self.env, check=True,
                              stdout=subprocess.PIPE, stderr=subprocess.PIPE)

    def check(self, expected, diagnostic=None, path="docs/api"):
        result = subprocess.run([sys.executable, str(SCRIPT), "--root", str(self.root), "--path", path],
                                capture_output=True, text=True, env=self.env)
        self.assertEqual(result.returncode, expected, result.stdout + result.stderr)
        if diagnostic:
            self.assertIn(diagnostic, result.stdout + result.stderr)

    def test_clean(self):
        self.check(0)

    def test_unrelated_change(self):
        (self.root / "unrelated.txt").write_text("new", encoding="utf-8")
        self.check(0)

    def test_modified(self):
        self.page.write_text("stale\n", encoding="utf-8")
        self.check(1, "docs/api/README.md")

    def test_deleted(self):
        self.page.unlink()
        self.check(1, "docs/api/README.md")

    def test_added(self):
        (self.api / "new.md").write_text("new\n", encoding="utf-8")
        self.check(1, "docs/api/new.md")

    def test_staged(self):
        self.page.write_text("staged\n", encoding="utf-8")
        self.git("add", "docs/api/README.md")
        self.check(1, "docs/api/README.md")

    def test_ignored(self):
        (self.api / "new.ignored").write_text("new\n", encoding="utf-8")
        self.check(1, "docs/api/new.ignored")

    def test_missing_committed_reference(self):
        self.git("rm", "docs/api/README.md")
        self.git("commit", "-qm", "remove reference")
        self.check(1, "no committed generated reference")

    def test_embedded_reference(self):
        path = "embedded/ilcpl/docs/api"
        self.check(1, "no committed generated reference", path)
        embedded = self.root / path
        embedded.mkdir(parents=True)
        page = embedded / "README.md"
        page.write_text("initial\n", encoding="utf-8")
        self.git("add", path)
        self.git("commit", "-qm", "embedded reference")
        self.check(0, path=path)
        page.write_text("stale\n", encoding="utf-8")
        self.check(1, path, path)
        self.check(0)

    def test_not_a_checkout(self):
        with tempfile.TemporaryDirectory() as other:
            result = subprocess.run([sys.executable, str(SCRIPT), "--root", other],
                                    capture_output=True, text=True, env=self.env)
            self.assertNotEqual(result.returncode, 0)


if __name__ == "__main__":
    unittest.main()
