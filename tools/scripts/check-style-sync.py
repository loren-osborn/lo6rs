#!/usr/bin/env python3
"""Require the embedded and standalone naming policies to be identical."""
import argparse
from pathlib import Path
import sys


PAIRS = (
    ("docs/development/coding-style.md", "embedded/ilcpl/docs/coding-style.md"),
    (".clang-tidy", "embedded/ilcpl/.clang-tidy"),
)


def check(root: Path) -> list[str]:
    errors = []
    for first, second in PAIRS:
        try:
            if (root / first).read_bytes() != (root / second).read_bytes():
                errors.append(f"Style policy differs: {first} != {second}")
        except OSError as error:
            errors.append(f"Cannot read style policy pair {first}, {second}: {error}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=Path(__file__).resolve().parents[2])
    errors = check(parser.parse_args().root)
    for error in errors:
        print(error, file=sys.stderr)
    return int(bool(errors))


if __name__ == "__main__":
    sys.exit(main())
