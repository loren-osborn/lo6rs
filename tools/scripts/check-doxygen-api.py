#!/usr/bin/env python3
"""Validate native class declarations and exception availability in Doxygen XML."""
import argparse
from collections import Counter, defaultdict
from pathlib import Path
import re
import subprocess
import tempfile
import xml.etree.ElementTree as ET

MACRO = re.compile(r"^\s*LO6RS_DECLARE_CLASS(?:_NO_BRIDGES|_CUSTOM_BRIDGES)?\(\s*(\w+)\s*,")
TAGS = re.compile(r"@(?:exceptionsonly|throwingoptin)\b")
NOTES = {
    "exceptionsonly": "Availability: requires compiler exception support (LO6RS_HAS_EXCEPTIONS).",
    "throwingoptin": "Availability: requires compiler exception support and LO6RS_ENABLE_EXCEPTIONS=1.",
}
PROFILES = {
    "no-propagation": "__cplusplus=202002L __cpp_exceptions=199711L LO6RS_ENABLE_EXCEPTIONS=0",
    "no-exceptions": "__cplusplus=202002L LO6RS_ENABLE_EXCEPTIONS=0",
}


def read_xml(directory, root):
    """Retain declaration locations: Doxygen can reuse IDs for constrained overloads."""
    result = {}
    if not (directory / "index.xml").is_file():
        raise ValueError(f"missing Doxygen index in {directory}")
    for path in directory.glob("*.xml"):
        parsed = ET.parse(path)
        for node in parsed.findall("./compounddef") + parsed.findall(".//memberdef"):
            location = node.find("location")
            if location is None or not location.get("file") or not location.get("line"):
                continue
            file = Path(location.get("file"))
            if file.is_absolute():
                try:
                    file = file.relative_to(root)
                except ValueError:
                    continue
            if file.parts[:2] != ("include", "lo6rs"):
                continue
            key = (file.as_posix(), int(location.get("line")), node.get("id"))
            result[key] = node
    if not result:
        raise ValueError(f"no LO6RS declarations in {directory}")
    return result


def availability(node):
    notes = {" ".join("".join(note.itertext()).split())
             for section in ("briefdescription", "detaileddescription", "inbodydescription")
             for note in node.findall(f"{section}//simplesect[@kind='note']")}
    return {tag for tag, text in NOTES.items() if text in notes}


def validate_macros(root, declarations):
    by_line = defaultdict(list)
    for (file, line, _), node in declarations.items():
        by_line[file, line].append(node)
    errors, count = [], 0
    for path in sorted((root / "include/lo6rs").rglob("*.hpp")):
        if path == root / "include/lo6rs/reflection/macros.hpp":
            continue
        file = path.relative_to(root).as_posix()
        lines = path.read_text(encoding="utf-8").splitlines()
        for line, source in enumerate(lines, 1):
            match = MACRO.match(source)
            if not match:
                continue
            count += 1
            # Doxygen associates a multiline macro expansion with its final
            # source line, whereas the invocation starts at the first line.
            end = line
            balance = source.count("(") - source.count(")")
            while balance > 0 and end < len(lines):
                balance += lines[end].count("(") - lines[end].count(")")
                end += 1
            members = {node.findtext("name"): node
                       for pos in range(line, end + 1) for node in by_line[file, pos]
                       if node.get("kind") == "function"}
            for name, static, const, virt in (
                ("GetStaticClassInfo", "yes", "no", "non-virtual"),
                ("GetClassInfo", "no", "yes", "virtual"),
                ("nativeAddress", "no", "yes", "virtual"),
                ("nativeExactClass", "no", "yes", "virtual"),
            ):
                node = members.get(name)
                if (node is None or node.get("prot") != "public" or
                        node.get("static") != static or node.get("const") != const or
                        node.get("virt") != virt or
                        not (node.findtext("qualifiedname") or "").endswith(f"::{match[1]}::{name}")):
                    errors.append(f"{file}:{line}: missing or incorrect {match[1]}::{name}")
            if {"getClassInfo", "staticClassInfo"} & members.keys():
                errors.append(f"{file}:{line}: obsolete class accessor extracted")
    if not count:
        errors.append("no native class macro invocations found")
    return count, errors


def validate_availability(root, full, without_propagation=None, without_exceptions=None):
    """Every explicit source annotation must survive extraction; compare actual profiles if supplied."""
    expected = Counter()
    for path in (root / "include/lo6rs").rglob("*.hpp"):
        for tag in TAGS.findall(path.read_text(encoding="utf-8")):
            expected[path.relative_to(root).as_posix(), tag[1:]] += 1
    notes = Counter()
    errors = []
    for key, node in full.items():
        tags = availability(node)
        if not tags:
            continue
        if len(tags) != 1:
            errors.append(f"{key[:2]}: conflicting availability annotations")
        for tag in tags:
            notes[key[0], tag] += 1
            if without_exceptions is not None and key in without_exceptions:
                errors.append(f"{key[:2]}: {node.findtext('name')} remains in exception-disabled API")
            if without_propagation is not None:
                if (key in without_propagation) != (tag == "exceptionsonly"):
                    errors.append(f"{key[:2]}: {node.findtext('name')} has incorrect opt-in availability")
    for (file, tag), count in sorted(expected.items()):
        if notes[file, tag] < count:
            errors.append(f"{file}: @{tag}: only {notes[file, tag]} of {count} source notes extracted")
    if not expected:
        errors.append("no exception availability annotations found")
    return sum(notes.values()), errors


def generate_profile(doxygen, root, work, name):
    output = work / name
    output.mkdir()
    configuration = work / (name + ".Doxyfile")
    configuration.write_text(
        (root / "Doxyfile").read_text(encoding="utf-8") +
        f'\nOUTPUT_DIRECTORY = "{output.as_posix()}"\nSTRIP_FROM_PATH = "{root.as_posix()}"\n' +
        f'PREDEFINED = {PROFILES[name]}\nGENERATE_HTML = NO\nQUIET = YES\n',
        encoding="utf-8")
    subprocess.run([doxygen, str(configuration)], cwd=root, check=True)
    return read_xml(output / "xml", root)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xml", type=Path, required=True, help="full-profile Doxygen XML directory")
    parser.add_argument("--source-root", type=Path, required=True)
    parser.add_argument("--doxygen", help="also generate and compare the two restricted XML profiles")
    args = parser.parse_args()
    try:
        root = args.source_root.resolve()
        full = read_xml(args.xml, root)
        count, errors = validate_macros(root, full)
        with tempfile.TemporaryDirectory(prefix="lo6rs-doxygen-profiles-") as temporary:
            profiles = [generate_profile(args.doxygen, root, Path(temporary), name)
                        for name in PROFILES] if args.doxygen else [None, None]
            note_count, availability_errors = validate_availability(root, full, *profiles)
        errors.extend(availability_errors)
        if errors:
            raise ValueError("\n".join(errors))
    except (OSError, ValueError, ET.ParseError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"LO6RS Doxygen API check failed: {exc}\n")
    print(f"Verified {count} native class macro invocations and {note_count} availability notes" +
          (" against all three compiler profiles." if args.doxygen else "."))


if __name__ == "__main__":
    main()
