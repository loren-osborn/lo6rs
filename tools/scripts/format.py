#!/usr/bin/env python3
"""Format project C++ sources or check the exact Git index without editing it."""

import argparse
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
SOURCE_DIRS = {"include", "src", "examples", "example", "benchmarks", "tests"}
EXTENSIONS = {".cpp", ".hpp", ".cc", ".hh", ".cxx", ".hxx", ".c", ".h", ".inl", ".ipp", ".tpp"}
VERSION = "18.1.8"
CONFIG = ".clang-format"


def run(args, **kwargs):
    return subprocess.run(args, cwd=ROOT, check=True, stdout=subprocess.PIPE, **kwargs).stdout


def git(*args):
    return run(["git", *args])


def names(data):
    return [os.fsdecode(name) for name in data.split(b"\0") if name]


def source(name):
    path = Path(name)
    return len(path.parts) > 1 and path.parts[0] in SOURCE_DIRS and path.suffix in EXTENSIONS


class FormatterUnavailable(RuntimeError):
    """No executable of the canonical formatter version was found."""


def formatter():
    override = os.environ.get("LO6RS_CLANG_FORMAT")
    candidates = [override] if override else ["clang-format-18", "clang-format"]
    for candidate in candidates:
        executable = shutil.which(candidate)
        if executable:
            version = run([executable, "--version"]).decode(errors="replace").strip()
            if re.search(r"\bclang-format version " + re.escape(VERSION) + r"(?=\s|$)", version):
                return executable
            print(f"Ignoring {executable}: {version}", file=sys.stderr)
    raise FormatterUnavailable(f"clang-format {VERSION} required; install it or set LO6RS_CLANG_FORMAT to its executable.")


def formatted(executable, style, name, content):
    # An explicit style path prevents a worktree or nested configuration from
    # changing the policy applied to the staged bytes.
    return run([executable, f"--style=file:{style}", f"--assume-filename={name}"], input=content)


def worktree(mode):
    executable = formatter()
    style = ROOT / CONFIG
    changed = []
    for directory in sorted(SOURCE_DIRS):
        if (ROOT / directory).is_symlink():
            continue
        for current, dirs, files in os.walk(ROOT / directory):
            dirs[:] = sorted(d for d in dirs if not (Path(current) / d).is_symlink())
            for filename in sorted(files):
                path = Path(current) / filename
                name = path.relative_to(ROOT).as_posix()
                if not source(name) or path.is_symlink() or not path.is_file():
                    continue
                original = path.read_bytes()
                result = formatted(executable, style, name, original)
                if result != original:
                    changed.append(name)
                    if mode == "format":
                        path.write_bytes(result)
    for name in changed:
        print(f"{'Formatted' if mode == 'format' else 'Needs formatting'}: {name}")
    if mode == "check" and changed:
        print("Run make format (or the CMake format target).", file=sys.stderr)
        return 1
    return 0


def staged():
    changed = set(names(git("diff", "--cached", "--name-only", "--no-renames", "-z", "--")))
    # Read index entries, not filesystem paths (including partially staged files).
    entries = {}
    for record in git("ls-files", "--stage", "-z").split(b"\0"):
        if not record:
            continue
        meta, raw_name = record.split(b"\t", 1)
        mode, oid, stage = meta.split()
        if stage == b"0" and mode in (b"100644", b"100755"):
            entries[os.fsdecode(raw_name)] = os.fsdecode(oid)
    selected = sorted(name for name in entries if source(name) and (name in changed or CONFIG in changed))
    if not selected and CONFIG not in changed:
        return 0
    if CONFIG not in entries:
        raise RuntimeError(f"{CONFIG} must be a regular staged file.")
    try:
        executable = formatter()
    except FormatterUnavailable as error:
        if os.environ.get("LO6RS_REQUIRE_CLANG_FORMAT") == "1":
            raise
        print(f"LO6RS formatting: WARNING: {error} "
              "Allowing commit, skipping staged formatting verification.", file=sys.stderr)
        return 0
    with tempfile.TemporaryDirectory(prefix="lo6rs-format-") as directory:
        style = Path(directory) / CONFIG
        style.write_bytes(git("cat-file", "blob", entries[CONFIG]))
        bad = []
        for name in selected:
            original = git("cat-file", "blob", entries[name])
            if formatted(executable, style, name, original) != original:
                bad.append(name)
    for name in bad:
        print(f"Staged content needs formatting: {name}", file=sys.stderr)
    if bad:
        print("Format the affected files and stage the intended changes again. "
              "For partially staged files, preserve/review unstaged edits; the hook never modifies either copy.", file=sys.stderr)
        return 1
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=["format", "check", "staged"])
    args = parser.parse_args()
    try:
        return staged() if args.mode == "staged" else worktree(args.mode)
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"LO6RS formatting: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
