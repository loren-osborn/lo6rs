#!/usr/bin/env python3
"""Integration tests of real Git hooks, using a deterministic formatter double."""

import os
from pathlib import Path
import shutil
import shlex
import subprocess
import sys
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[2]


class FormattingTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        # Initialize the immutable baseline only once. Each scenario still
        # receives its own independent repository, Git index and fake binary.
        temp = tempfile.TemporaryDirectory(prefix="lo6rs hook template ")
        cls.addClassCleanup(temp.cleanup)
        cls.template = Path(temp.name)
        root = cls.template / "repo"
        root.mkdir()
        env = os.environ.copy()
        for key in list(env):
            if key.startswith("GIT_"):
                del env[key]
        env.pop("LO6RS_REQUIRE_CLANG_FORMAT", None)
        env.pop("LO6RS_CLANG_FORMAT_VERSION", None)
        env.update(GIT_CONFIG_NOSYSTEM="1", GIT_CONFIG_GLOBAL=os.devnull,
                   LO6RS_PYTHON=sys.executable)
        cls.base_env = env
        shutil.copytree(SOURCE / "tools/scripts", root / "tools/scripts")
        shutil.copy(SOURCE / ".clang-format", root / ".clang-format")
        (root / "src").mkdir()
        (root / "src/a space.cpp").write_bytes(b"GOOD\n")
        # Exercise the real hook with a standard-library-only interpreter;
        # do not repeatedly load unrelated site packages for the test double.
        interpreter = cls.template / "python-no-site"
        interpreter.write_text(f'#!/bin/sh\nexec {shlex.quote(sys.executable)} -S "$@"\n')
        interpreter.chmod(0o755)
        env["LO6RS_PYTHON"] = str(interpreter)
        fake = cls.template / "formatter"
        # This is a sentinel-based formatter double, not a C++ parser.
        # Use only shell builtins for its tiny ASCII fixtures: launching a
        # Python interpreter for each version query and each blob is redundant.
        fake.write_text(r'''#!/bin/sh
set -eu
if [ "$1" = --version ]; then
    printf '%s\n' 'clang-format version 18.1.8'
    exit 0
fi
style=
for arg do
    case "$arg" in --style=file:*) style=${arg#--style=file:} ;; esac
done
[ -n "$style" ]
policy=0
while IFS= read -r line; do
    case "$line" in *NEW_POLICY*) policy=1 ;; esac
done < "$style"
while IFS= read -r line; do
    case "$line" in BAD*) line=GOOD${line#BAD} ;; esac
    if [ "$policy" = 1 ]; then
        case "$line" in GOOD*) line=NEW${line#GOOD} ;; esac
    fi
    printf '%s\n' "$line"
done
''')
        fake.chmod(0o755)
        for args in (("init", "-q"), ("config", "user.email", "test@example.invalid"),
                     ("config", "user.name", "Formatting Test"), ("add", "."),
                     ("commit", "-qm", "initial")):
            subprocess.run(["git", *args], cwd=root, env=env, check=True,
                           stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        # Install once into the baseline. The installer has its own explicit
        # absent-hook/idempotence/conflict scenarios below.
        subprocess.run([sys.executable, "-S", "tools/scripts/install-hooks.py", "install"],
                       cwd=root, env=env, check=True, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE)

    def setUp(self):
        self.temp = tempfile.TemporaryDirectory(prefix="lo6rs hook test ")
        self.addCleanup(self.temp.cleanup)
        shutil.copytree(self.template, self.temp.name, dirs_exist_ok=True)
        self.root = Path(self.temp.name) / "repo"
        self.file = self.root / "src/a space.cpp"
        self.fake = Path(self.temp.name) / "formatter"
        self.env = self.base_env.copy()
        self.env["LO6RS_CLANG_FORMAT"] = str(self.fake)
        if self._testMethodName in ("test_hook_install_uninstall_and_conflict",
                                    "test_custom_hooks_path_not_overwritten"):
            (self.root / ".git/hooks/pre-commit").unlink()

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
        return self.run_command(sys.executable, "-S", f"tools/scripts/{name}.py", mode, **kwargs)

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

    def test_embedded_staged_formatting(self):
        embedded = self.root / "embedded/ilcpl"
        (embedded / "tools/scripts").mkdir(parents=True)
        shutil.copy(SOURCE / "embedded/ilcpl/tools/scripts/format.py", embedded / "tools/scripts")
        shutil.copy(SOURCE / "embedded/ilcpl/.clang-format", embedded / ".clang-format")
        source = embedded / "include/ilcpl/test.hpp"
        source.parent.mkdir(parents=True)
        source.write_bytes(b"GOOD\n")
        self.git("add", "embedded/ilcpl")
        self.git("commit", "-qm", "embedded fixture")
        source.write_bytes(b"BAD\n")
        self.git("add", "embedded/ilcpl")
        source.write_bytes(b"GOOD changed\n")  # a clean worktree must not conceal bad staged bytes
        result = self.git("commit", "-qm", "bad embedded", ok=False)
        self.assertEqual(source.read_bytes(), b"GOOD changed\n")
        self.run_command(sys.executable, "-S", str(embedded / "tools/scripts/format.py"), "format")
        self.git("add", "embedded/ilcpl")
        self.git("commit", "-qm", "good embedded")

    def use_iterating_formatter(self):
        # Each invocation rewrites exactly one marker, or oscillates forever.
        # Keep the existing fake executable/version/policy discovery contract.
        self.calls = Path(self.temp.name) / "format-calls"
        self.env["FORMAT_CALLS"] = str(self.calls)
        self.fake.write_text(self.fake.read_text().replace(
            'style=\n', 'printf "%s\\n" pass >> "$FORMAT_CALLS"\nstyle=\n', 1).replace(
            'case "$line" in BAD*) line=GOOD${line#BAD} ;; esac',
            """case "$line" in
                STEP5*) line=STEP4${line#STEP5} ;;
                STEP4*) line=STEP3${line#STEP4} ;;
                STEP3*) line=STEP2${line#STEP3} ;;
                STEP2*) line=STEP1${line#STEP2} ;;
                STEP1*) line=GOOD${line#STEP1} ;;
                LOOP0*) line=LOOP1${line#LOOP0} ;;
                LOOP1*) line=LOOP0${line#LOOP1} ;;
                BAD*) line=GOOD${line#BAD} ;;
            esac"""))

    def test_format_converges_and_hook_accepts(self):
        self.use_iterating_formatter()
        for initial in (b"STEP3\n", b"STEP5\n"):
            with self.subTest(initial=initial):
                self.file.write_bytes(initial)
                before = self.git("write-tree")
                self.script("format", "check", ok=False)
                self.assertEqual(initial, self.file.read_bytes())
                self.calls.unlink()
                self.script("format", "format")
                self.assertEqual(int(initial[4:5]) + 1, len(self.calls.read_bytes().splitlines()))
                self.assertEqual(b"GOOD\n", self.file.read_bytes())
                self.assertEqual(before, self.git("write-tree"))
                self.script("format", "check")
        self.file.write_bytes(b"STEP3 changed\n")
        self.script("format", "format")
        self.git("add", str(self.file))
        self.git("commit", "-qm", "converged")
        self.assertEqual(b"GOOD changed\n", self.git("show", "HEAD:src/a space.cpp"))

    def test_format_stops_after_five_passes_and_fails(self):
        self.use_iterating_formatter()
        self.file.write_bytes(b"LOOP0\n")
        before = self.git("write-tree")
        result = self.script("format", "format", ok=False)
        self.assertIn(b"5", result.stderr)
        self.assertIn(b"src/a space.cpp", result.stderr)
        self.assertEqual(6, len(self.calls.read_bytes().splitlines()))
        self.assertEqual(b"LOOP1\n", self.file.read_bytes())
        self.assertEqual(before, self.git("write-tree"))
        self.script("format", "check", ok=False)
        self.assertEqual(b"LOOP1\n", self.file.read_bytes())

    def test_alife_example_directory_is_covered(self):
        example = self.root / "examples/alife/main.cpp"
        example.parent.mkdir(parents=True)
        example.write_bytes(b"BAD\n")
        self.script("format", "check", ok=False)
        self.script("format", "format")
        self.assertEqual(example.read_bytes(), b"GOOD\n")
        example.write_bytes(b"BAD\n")
        self.git("add", str(example))
        self.git("commit", "-qm", "bad example", ok=False)
        example.write_bytes(b"GOOD\n")
        self.git("add", str(example))
        self.git("commit", "-qm", "good example")

    def test_reject_bad_index_even_when_worktree_is_good(self):
        self.file.write_bytes(b"BAD\n")
        self.git("add", str(self.file))
        self.file.write_bytes(b"GOOD\n")
        before = self.git("write-tree")
        self.git("commit", "-qm", "bad", ok=False)
        self.assertEqual(self.git("write-tree"), before)
        self.assertEqual(self.file.read_bytes(), b"GOOD\n")

    def test_accept_good_index_preserve_unstaged_changes(self):
        self.file.write_bytes(b"GOOD staged\n")
        self.git("add", str(self.file))
        self.file.write_bytes(b"BAD unstaged\n")
        self.git("commit", "-qm", "good")
        self.assertEqual(self.git("show", "HEAD:src/a space.cpp"), b"GOOD staged\n")
        self.assertEqual(self.file.read_bytes(), b"BAD unstaged\n")

    def test_policy_change_checks_all_index_sources_not_worktree_policy(self):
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
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.git("rm", str(self.file))
        (self.root / "README.md").write_text("text")
        self.git("add", "README.md")
        self.git("commit", "-qm", "remove")

    def test_missing_formatter_warns_and_allows_commit(self):
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.file.write_bytes(b"BAD changed\n")
        self.git("add", str(self.file))
        before = self.git("write-tree")
        result = self.run_command("git", "commit", "-qm", "missing")
        self.assertIn(b"WARNING", result.stderr)
        self.assertIn(b"skipping", result.stderr)
        self.assertEqual(self.git("rev-parse", "HEAD^{tree}"), before)
        self.assertEqual(self.file.read_bytes(), b"BAD changed\n")

    def test_wrong_formatter_warns_and_allows_commit(self):
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "17.0.6"))
        self.file.write_bytes(b"BAD changed\n")
        self.git("add", str(self.file))
        result = self.run_command("git", "commit", "-qm", "wrong")
        self.assertIn(b"WARNING", result.stderr)
        self.assertIn(b"17.0.6", result.stderr)

    def test_modern_formatter_accepted_by_targets_and_hook(self):
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "23.1.1"))
        self.file.write_bytes(b"BAD\n")
        self.script("format", "format")
        self.script("format", "check")
        self.file.write_bytes(b"BAD changed\n")
        self.git("add", str(self.file))
        self.git("commit", "-qm", "bad modern", ok=False)
        self.file.write_bytes(b"GOOD changed\n")
        self.git("add", str(self.file))
        self.git("commit", "-qm", "good modern")

    def test_optional_exact_version_pin(self):
        self.env["LO6RS_CLANG_FORMAT_VERSION"] = "23.1.1"
        self.script("format", "check", ok=False)
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "23.1.1"))
        self.script("format", "check")
        self.env["LO6RS_CLANG_FORMAT_VERSION"] = "23"
        result = self.script("format", "check", ok=False)
        self.assertIn(b"major.minor.patch", result.stderr)

    def test_versioned_executable_discovery(self):
        del self.env["LO6RS_CLANG_FORMAT"]
        bin_dir = Path(self.temp.name) / "bin"
        bin_dir.mkdir()
        versioned = bin_dir / "clang-format-23"
        shutil.copy2(self.fake, versioned)
        versioned.write_text(versioned.read_text().replace("18.1.8", "23.1.1"))
        (bin_dir / "python3").symlink_to(sys.executable)
        self.env["PATH"] = str(bin_dir)
        self.script("format", "check")

    def test_explicit_targets_require_formatter(self):
        self.file.write_bytes(b"BAD\n")
        for executable in ("/missing/clang-format", str(self.fake)):
            self.env["LO6RS_CLANG_FORMAT"] = executable
            self.fake.write_text(self.fake.read_text().replace("18.1.8", "17.0.6"))
            for mode in ("format", "check"):
                with self.subTest(executable=executable, mode=mode):
                    result = self.script("format", mode, ok=False)
                    self.assertIn(b"18 or newer required", result.stderr)
                    self.assertEqual(self.file.read_bytes(), b"BAD\n")

    def test_strict_hook_requires_formatter(self):
        self.file.write_bytes(b"GOOD changed\n")
        self.git("add", str(self.file))
        self.env["LO6RS_REQUIRE_CLANG_FORMAT"] = "1"
        self.env["LO6RS_CLANG_FORMAT"] = "/missing/clang-format"
        self.git("commit", "-qm", "missing", ok=False)
        self.env["LO6RS_CLANG_FORMAT"] = str(self.fake)
        self.fake.write_text(self.fake.read_text().replace("18.1.8", "17.0.6"))
        self.git("commit", "-qm", "wrong", ok=False)

    def test_formatter_execution_failure_still_rejects_commit(self):
        self.fake.write_text(self.fake.read_text().replace("style=\n", "exit 2\nstyle=\n", 1))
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
        self.git("rm", ".clang-format")
        self.git("commit", "-qm", "remove policy", ok=False)

    def test_rename_and_new_source(self):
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
