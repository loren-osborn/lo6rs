#!/usr/bin/env python3
"""Generate a checked-in, GitHub-readable API reference from Doxygen XML."""
import argparse
from pathlib import Path
import sys
import xml.etree.ElementTree as ET

sys.path.insert(0, str(Path(__file__).resolve().parent / "reference"))
from xml_model import links_for, read_compounds
from markdown import GENERATED, compound_page, index_page


def generate(xml, output, root):
    # Parse and render everything before replacing any previous generated page.
    if output.is_symlink():
        raise ValueError("refusing a symlink as output directory")
    output = output.resolve()
    root = root.resolve()
    compounds = read_compounds(xml, root)
    links = links_for(compounds)
    pages = {c.page: compound_page(c, links, root, output) for c in compounds}
    if "README.md" in pages:
        raise ValueError("compound collides with the reference index")
    pages["README.md"] = index_page(compounds, root, output)
    old = []
    if output.exists():
        for path in output.iterdir():
            if (path.is_symlink() or not path.is_file() or path.suffix != ".md" or
                    not path.read_text(encoding="utf-8").startswith(GENERATED + "\n")):
                raise ValueError(f"refusing to overwrite non-generated entry: {path}")
            old.append(path)
    output.mkdir(parents=True, exist_ok=True)
    for name, contents in pages.items():
        with (output / name).open("w", encoding="utf-8", newline="\n") as page:
            page.write(contents)
    for path in old:
        if path.name not in pages:
            path.unlink()
    return len(compounds)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xml", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--source-root", type=Path, required=True)
    args = parser.parse_args()
    try:
        count = generate(args.xml, args.output, args.source_root)
    except (OSError, ValueError, ET.ParseError) as exc:
        parser.exit(1, f"ILCPL reference generation failed: {exc}\n")
    print(f"Generated {count} compound pages and an index in {args.output}")


if __name__ == "__main__":
    main()
