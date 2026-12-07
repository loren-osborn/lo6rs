#!/usr/bin/env python3
"""Check that regenerated docs/api exactly matches the committed Git snapshot."""
import argparse
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2],
                        help="repository root (defaults to the LO6RS checkout)")
    parser.add_argument("--path", default="docs/api", choices=["docs/api", "embedded/ilcpl/docs/api"],
                        help="committed reference directory to check")
    args = parser.parse_args()
    try:
        # Unlike git diff alone, status sees both staged/unstaged changes and
        # newly generated files, including files hidden by an ignore rule.
        prefix = subprocess.check_output(["git", "rev-parse", "--show-prefix"], cwd=args.root)
        if prefix.strip():
            raise ValueError("run against the repository root")
        status = subprocess.check_output(
            ["git", "status", "--porcelain=v1", "--untracked-files=all", "--ignored=matching",
             "--", args.path], cwd=args.root)
        tracked = subprocess.check_output(["git", "ls-tree", "-r", "--name-only", "HEAD", "--", args.path],
                                          cwd=args.root)
        if not tracked.strip():
            raise ValueError(f"no committed generated reference under {args.path}")
        if status:
            print("Generated API reference differs from the committed snapshot:", file=sys.stderr)
            print(status.decode(errors="replace"), file=sys.stderr, end="")
            print("Regenerate using the pinned Doxygen version and commit all additions, changes and deletions.",
                  file=sys.stderr)
            return 1
    except (OSError, subprocess.CalledProcessError, ValueError) as exc:
        print(f"Cannot verify generated reference: {exc}", file=sys.stderr)
        return 1
    print("Generated API reference matches the committed snapshot.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
