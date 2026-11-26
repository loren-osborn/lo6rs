#!/usr/bin/env python3
"""Integration tests of real Git hooks, using a deterministic formatter double."""

import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[2]


class FormattingTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="lo6rs hook test ")
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name) / "repo"
        self.root.mkdir()
        self.env = os.environ.copy()
        # Git exports these variables to hooks and some test runners.
        for key in list(self.env):
            if key.startswith("GIT_"):
                del self.env[key]
        self.env.pop("LO6RS_REQUIRE_CLANG_FORMAT", None)
        self.env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull,
                        LO6RS_PYTHON=sys.executable)
        shutil.copytree(SOURCE / "tools/scripts", self.root / "tools/scripts")
        shutil.copy(SOURCE / ".clang-format", self.root / ".clang-format")
        (self.root / "src").mkdir()
        self.file = self.root / "src/a space.cpp"
        self.file.write_bytes(b"GOOD\n")
        self.fake = Path(self.temp.name) / "formatter"
        self.fake.write_text("""#!/usr/bin/env python3
import pathlib, sys
if '--version' in sys.argv:
    print('clang-format version 18.1.8')
else:
    style = pathlib.Path(next(a[13:] for a in sys.argv if a.startswith('--style=file:')))
    data = sys.stdin.buffer.read().replace(b'BAD', b'GOOD')
    if b'NEW_POLICY' in style.read_bytes():
        data = data.replace(b'GOOD', b'NEW')
    sys.stdout.buffer.write(data)
""")
        self.fake.chmod(0o755)
        self.env["LO6RS_CLANG_FORMAT"] = str(self.fake)
        self.git("init", "-q")
        self.git("config", "user.email", "test@example.invalid")
        self.git("config", "user.name", "Formatting Test")
        self.git("add", ".")
        self.git("commit", "-qm", "initial")

    def run_command(self, *args, ok=True):
        result = subprocess.run(args, cwd=self.root, env=self.env, stdout=subprocess.PIPE,
                                stderr=subprocess.PIPE)
        if ok:
            self.assertEqual(result.returncode, 0, result.stderr.decode(errors="replace"))
        else:
            self.assertNotEqual(result.returncode, 0, result.stdout.decode(errors="replace"))
        return result

    def git(self, *args, **kwargs):
        return self.run_command("git", *args, **kwargs).stdout

    def script(self, name, mode, **kwargs):
        return self.run_command(sys.executable, f"tools/scripts/{name}.py", mode, **kwargs)

    def install(self):
        self.script("install-hooks", "install")

    def test_format_check_and_idempotence(self):
        self.file.write_bytes(b"BAD\n")
        ignored = self.root / "not-source.cpp"
        ignored.write_bytes(b"BAD\n")
        self.script("format", "check", ok=False)
        self.assertEqual(self.file.read_bytes(), b"BAD\n")
        self.script("format", "format")
        self.script("format", "check")
        self.assertEqual(self.file.read_bytes(), b"GOOD\n")
        self.assertEqual(ignored.read_bytes(), b"BAD\n")
        self.assertEqual(self.script("format", "format").stdout, b"")

    def test_singular_example_directory_is_covered(self):
        example = self.root / "example/alife/main.cpp"
        example.parent.mkdir(parents=True)
        example.write_bytes(b"BAD\n")
        self.script("format", "check", ok=False)
        self.script("format", "format")
        self.assertEqual(example.read_bytes(), b"GOOD\n")
        self.install()
        example.write_bytes(b"BAD\n")
        self.git("add", str(example))
        self.git("commit", "-qm", "bad example", ok=False)
        example.write_bytes(b"GOOD\n")
        self.git("add", str(example))
        self.git("commit", "-qm", "good example")

    def test_reject_bad_index_even_when_worktree_is_good(self):
        self.install()
        self.file.write_bytes(b"BAD\n")
        self.git("add", str(self.file))
        self.file.write_bytes(b"GOOD\n")
        before = self.git("write-tree")
        self.git("commit", "-qm", "bad", ok=False)
        self.assertEqual(self.git("write-tree"), before)
        self.assertEqual(self.file.read_bytes(), b"GOOD\n")

    def test_accept_good_index_preserve_unstaged_changes(self):
        self.install()
        self.file.write_bytes(b"GOOD staged\n")
        self.git("add", str(self.file))
        self.file.write_bytes(b"BAD unstaged\n")
        self.git("commit", "-qm", "good")
        self.assertEqual(self.git("show", "HEAD:src/a space.cpp"), b"GOOD staged\n")
        self.assertEqual(self.file.read_bytes(), b"BAD unstaged\n")

    def test_policy_change_checks_all_index_sources_not_worktree_policy(self):
        self.install()
        config = self.root / ".clang-format"
        original = config.read_bytes()
        config.write_bytes(original + b"# NEW_POLICY\n")
        self.git("add", ".clang-format")
        config.write_bytes(original)
        self.git("commit", "-qm", "policy", ok=False)
        self.file.write_bytes(b"NEW\n")
        self.git("add", str(self.file))
        self.git("commit", "-qm", "policy fixed")

    def test_delete_and_non_source_commit_without_formatter(self):
        self.install()
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.git("rm", str(self.file))
        (self.root / "README.md").write_text("text")
        self.git("add", "README.md")
        self.git("commit", "-qm", "remove")

    def test_missing_formatter_warns_and_allows_commit(self):
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.install()
        self.file.write_bytes(b"BAD changed\n")
        self.git("add", str(self.file))
        before = self.git("write-tree")
        result = self.run_command("git", "commit", "-qm", "missing")
        self.assertIn(b"WARNING", result.stderr)
        self.assertIn(b"skipping", result.stderr)
        self.assertEqual(self.git("rev-parse", "HEAD^{tree}"), before)
        self.assertEqual(self.file.read_bytes(), b"BAD changed\n")

    def test_wrong_formatter_warns_and_allows_commit(self):
        self.install()
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "99.0.0"))
        self.file.write_bytes(b"BAD changed\n")
        self.git("add", str(self.file))
        result = self.run_command("git", "commit", "-qm", "wrong")
        self.assertIn(b"WARNING", result.stderr)
        self.assertIn(b"99.0.0", result.stderr)

    def test_explicit_targets_require_formatter(self):
        self.file.write_bytes(b"BAD\n")
        for executable in ("/missing/clang-format", str(self.fake)):
            self.env["LO6RS_CLANG_FORMAT"] = executable
            self.fake.write_text(self.fake.read_text().replace("18.1.8", "99.0.0"))
            for mode in ("format", "check"):
                with self.subTest(executable=executable, mode=mode):
                    result = self.script("format", mode, ok=False)
                    self.assertIn(b"18.1.8 required", result.stderr)
                    self.assertEqual(self.file.read_bytes(), b"BAD\n")

    def test_strict_hook_requires_formatter(self):
        self.install()
        self.file.write_bytes(b"GOOD changed\n")
        self.git("add", str(self.file))
        self.env["LO6RS_REQUIRE_CLANG_FORMAT"] = "1"
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.git("commit", "-qm", "missing", ok=False)
        self.env["LO6RS_CLANG_FORMAT"] = str(self.fake)
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "99.0.0"))
        self.git("commit", "-qm", "wrong", ok=False)

    def test_formatter_execution_failure_still_rejects_commit(self):
        self.install()
        self.fake.write_text(self.fake.read_text().replace("data = sys.stdin", "sys.exit(2)\n    data = sys.stdin"))
        self.file.write_bytes(b"GOOD changed\n")
        self.git("add", str(self.file))
        self.git("commit", "-qm", "formatter failed", ok=False)

    def test_hook_install_uninstall_and_conflict(self):
        hook = self.root / ".git/hooks/pre-commit"
        self.install()
        before = hook.read_bytes()
        self.install()
        self.assertEqual(hook.read_bytes(), before)
        self.assertTrue(os.access(hook, os.X_OK))
        self.script("install-hooks", "uninstall")
        self.script("install-hooks", "uninstall")
        self.assertFalse(hook.exists())
        hook.write_bytes(b"foreign hook\n")
        self.script("install-hooks", "install", ok=False)
        self.script("install-hooks", "uninstall", ok=False)
        self.assertEqual(hook.read_bytes(), b"foreign hook\n")

    def test_custom_hooks_path_not_overwritten(self):
        self.git("config", "core.hooksPath", "custom-hooks")
        self.script("install-hooks", "install", ok=False)
        self.assertFalse((self.root / "custom-hooks").exists())

    def test_missing_policy_rejected(self):
        self.install()
        self.git("rm", ".clang-format")
        self.git("commit", "-qm", "remove policy", ok=False)

    def test_rename_and_new_source(self):
        self.install()
        self.git("mv", str(self.file), "src/new.cpp")
        new = self.root / "src/new.cpp"
        new.write_bytes(b"BAD\n")
        self.git("add", str(new))
        self.git("commit", "-qm", "rename", ok=False)
        new.write_bytes(b"GOOD\n")
        self.git("add", str(new))
        self.git("commit", "-qm", "rename good")


if __name__ == "__main__":
    unittest.main()
