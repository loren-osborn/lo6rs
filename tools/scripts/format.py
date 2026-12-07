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
SOURCE_DIRS = {"include", "src", "examples", "benchmarks", "tests"}
EXTENSIONS = {".cpp", ".hpp", ".cc", ".hh", ".cxx", ".hxx", ".c", ".h", ".inl", ".ipp", ".tpp"}
MIN_MAJOR = 18
MAX_FORMAT_PASSES = 5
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
    """No compatible formatter executable was found."""


def formatter():
    override = os.environ.get("LO6RS_CLANG_FORMAT")
    pin = os.environ.get("LO6RS_CLANG_FORMAT_VERSION")
    if pin and not re.fullmatch(r"\d+\.\d+\.\d+", pin):
        raise RuntimeError("LO6RS_CLANG_FORMAT_VERSION must be an exact major.minor.patch version")
    requirement = f"clang-format {pin}" if pin else f"clang-format {MIN_MAJOR} or newer"
    candidates = [override] if override else ["clang-format"]
    if not override:
        majors = set()
        for directory in os.get_exec_path():
            try:
                for name in os.listdir(directory or os.curdir):
                    match = re.fullmatch(r"clang-format-(\d+)(?:\.exe)?", name)
                    if match:
                        majors.add(int(match[1]))
            except OSError:
                continue
        candidates.extend(f"clang-format-{major}" for major in sorted(majors, reverse=True))
    for candidate in candidates:
        executable = shutil.which(candidate)
        if executable:
            version = run([executable, "--version"]).decode(errors="replace").strip()
            match = re.search(r"\bclang-format version (\d+)\.(\d+)\.(\d+)(?=[\s+.-]|$)", version)
            if match and int(match[1]) >= MIN_MAJOR and (not pin or ".".join(match.groups()) == pin):
                return executable
            print(f"Ignoring {executable}: {version}", file=sys.stderr)
    raise FormatterUnavailable(f"{requirement} required; install it or set LO6RS_CLANG_FORMAT to its executable.")


def formatted(executable, style, name, content):
    # An explicit style path prevents a worktree or nested configuration from
    # changing the policy applied to the staged bytes.
    return run([executable, f"--style=file:{style}", f"--assume-filename={name}"], input=content)


def format_until_stable(executable, style, name, path, original):
    """Apply at most five rewrites; verify the last result without writing it.

    The unchanged-output test is exactly the check used by format-check and
    the staged hook. Reuse the output as the next pass's input, so stable
    files need only one formatter invocation, not an entire extra tree scan.
    Return whether the final bytes changed and whether they are stable.
    """
    content = original
    for _ in range(MAX_FORMAT_PASSES):
        result = formatted(executable, style, name, content)
        if result == content:
            return content != original, True
        path.write_bytes(result)
        content = result
    return content != original, formatted(executable, style, name, content) == content


def worktree(mode):
    executable = formatter()
    style = ROOT / CONFIG
    changed = []
    unstable = []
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
                if mode == "format":
                    modified, stable = format_until_stable(executable, style, name, path, original)
                    if modified:
                        changed.append(name)
                    if not stable:
                        unstable.append(name)
                elif formatted(executable, style, name, original) != original:
                    changed.append(name)
    for name in changed:
        print(f"{'Formatted' if mode == 'format' else 'Needs formatting'}: {name}")
    if unstable:
        for name in unstable:
            print(f"Formatting did not stabilize after {MAX_FORMAT_PASSES} passes: {name}", file=sys.stderr)
        print("Review the affected files; the last formatting pass remains in the working tree.",
              file=sys.stderr)
        return 1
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
        if args.mode != "staged":
            return worktree(args.mode)
        result = staged()
        embedded = ROOT / "embedded/ilcpl/tools/scripts/format.py"
        if result == 0 and embedded.is_file():
            result = subprocess.run([sys.executable, "-B", "-S", str(embedded), "staged"],
                                    cwd=ROOT).returncode
        return result
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        print(f"LO6RS formatting: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
