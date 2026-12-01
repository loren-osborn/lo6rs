"""Read the documented subset of Doxygen's index/compound XML schema."""
from dataclasses import dataclass
from pathlib import Path
import re
import xml.etree.ElementTree as ET


KINDS = {"class", "struct", "union", "namespace", "file"}


def plain(element):
    """Declarations use the literal XML text, not Markdown-rendered links."""
    return "".join(element.itertext()).strip() if element is not None else ""


def child_text(element, key):
    return plain(element.find(key))


def checked_id(value):
    if not value or not re.fullmatch(r"[A-Za-z0-9_][A-Za-z0-9_.-]*", value):
        raise ValueError(f"invalid Doxygen reference ID: {value!r}")
    return value


def source_file(location, root):
    """Do not emit host-specific or out-of-repository source paths."""
    if location is None or not location.get("file"):
        return None
    try:
        path = (root / location.get("file")).resolve().relative_to(root)
    except ValueError:
        return None
    if path.parts[:2] != ("include", "lo6rs") or not (root / path).is_file():
        return None
    return path


@dataclass
class Compound:
    id: str
    kind: str
    name: str
    definition: ET.Element

    @property
    def page(self):
        return self.id + ".md"

    @property
    def members(self):
        return [m for m in self.definition.findall("sectiondef/memberdef")
                if m.get("prot", "public") != "private"]

    def member_entries(self):
        """Preserve each XML occurrence, with a unique page-local anchor.

        Doxygen can reuse IDs for distinct constrained template declarations.
        Reserve all original IDs before adding suffixes so that a synthetic
        anchor cannot displace another declaration's original reference.
        """
        members = self.members
        reserved = {checked_id(node.get("id")) for member in members
                    for node in [member, *member.findall("enumvalue")]}
        used = set()

        def anchor(node):
            identity = checked_id(node.get("id"))
            target = identity
            if target in used:
                suffix = 2
                while f"{identity}-{suffix}" in reserved or f"{identity}-{suffix}" in used:
                    suffix += 1
                target = f"{identity}-{suffix}"
            used.add(target)
            return target

        for member in members:
            member_anchor = anchor(member)
            values = [(value, anchor(value)) for value in member.findall("enumvalue")]
            yield member, member_anchor, values


def read_compounds(xml, root):
    index = ET.parse(xml / "index.xml").getroot()
    if index.tag != "doxygenindex":
        raise ValueError("expected Doxygen index.xml")
    compounds = []
    seen = set()
    for entry in index.findall("compound"):
        kind = entry.get("kind")
        if kind not in KINDS:
            continue
        identity = checked_id(entry.get("refid"))
        if identity in seen:
            raise ValueError(f"duplicate compound ID: {identity}")
        seen.add(identity)
        doc = ET.parse(xml / (identity + ".xml")).getroot()
        definition = doc.find("compounddef")
        if (definition is None or definition.get("id") != identity or
                definition.get("kind") != kind):
            raise ValueError(f"mismatched compound definition: {identity}")
        name = child_text(definition, "compoundname")
        if not name:
            raise ValueError(f"missing compound name: {identity}")
        location = source_file(definition.find("location"), root)
        if kind == "namespace":
            if name != "lo6rs" and not name.startswith("lo6rs::"):
                continue
        elif location is None:
            continue
        if kind == "file":
            name = location.as_posix()
        compounds.append(Compound(identity, kind, name, definition))
    if not compounds:
        raise ValueError("no LO6RS compounds found in Doxygen XML")
    return sorted(compounds, key=lambda c: (c.name, c.kind, c.id))


def links_for(compounds):
    """Member IDs may be repeated in both file and namespace compounds.

    Prefer the canonical owning compound (the member ID's prefix), if present.
    Otherwise retain the first deterministic occurrence.
    """
    links = {c.id: c.page for c in compounds}
    for compound in compounds:
        for member, anchor, values in compound.member_entries():
            identity = member.get("id")
            canonical_owner = identity.startswith(compound.id + "_1")
            for node, node_anchor in [(member, anchor), *values]:
                refid = node.get("id")
                # A Doxygen ref only identifies the original ID, not a
                # particular occurrence. Keep the first local occurrence.
                if node_anchor != refid:
                    continue
                target = compound.page + "#" + node_anchor
                if canonical_owner:
                    links[refid] = target
                else:
                    links.setdefault(refid, target)
    return links
