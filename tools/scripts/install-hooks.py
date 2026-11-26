#!/usr/bin/env python3
"""Install or remove the LO6RS pre-commit hook without replacing other hooks."""

import argparse
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]


def git(*args):
    return subprocess.run(["git", *args], cwd=ROOT, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, check=False)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["install", "uninstall"])
    args = parser.parse_args()
    try:
        top = git("rev-parse", "--show-toplevel")
        if top.returncode or Path(top.stdout.rstrip("\n")).resolve() != ROOT:
            raise RuntimeError("run from a standalone LO6RS Git checkout, not a source archive or embedded source tree")
        custom = git("config", "--get", "core.hooksPath")
        if custom.returncode == 0:
            raise RuntimeError("core.hooksPath is configured; integrate tools/scripts/pre-commit manually into your hook manager")
        if custom.returncode != 1:
            raise RuntimeError(custom.stderr.strip() or "could not read Git hook configuration")
        result = git("rev-parse", "--git-path", "hooks")
        if result.returncode:
            raise RuntimeError(result.stderr.strip())
        directory = ROOT / result.stdout.rstrip("\n")
        target = directory / "pre-commit"
        content = (ROOT / "tools/scripts/pre-commit").read_bytes()
        if target.is_symlink() or (target.exists() and (not target.is_file() or target.read_bytes() != content)):
            raise RuntimeError(f"{target} is not the LO6RS hook; refusing to replace or remove it")
        if args.action == "install":
            directory.mkdir(parents=True, exist_ok=True)
            if not target.exists():
                with target.open("xb") as handle:
                    handle.write(content)
            target.chmod(target.stat().st_mode | 0o111)
            print(f"Installed LO6RS hook: {target}")
        elif target.exists():
            target.unlink()
            print(f"Removed LO6RS hook: {target}")
        else:
            print("LO6RS hook is not installed.")
        return 0
    except (OSError, RuntimeError) as error:
        print(f"LO6RS hooks: {error}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())
