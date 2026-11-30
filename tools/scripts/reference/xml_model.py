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
        seen = set()
        for member in compound.members:
            identity = checked_id(member.get("id"))
            if identity in seen:
                raise ValueError(f"duplicate member in {compound.id}: {identity}")
            seen.add(identity)
            target = compound.page + "#" + identity
            if identity.startswith(compound.id + "_1"):
                links[identity] = target
            else:
                links.setdefault(identity, target)
            for value in member.findall("enumvalue"):
                enum_id = checked_id(value.get("id"))
                if enum_id in seen:
                    raise ValueError(f"duplicate enum value in {compound.id}: {enum_id}")
                seen.add(enum_id)
                enum_target = compound.page + "#" + enum_id
                if identity.startswith(compound.id + "_1"):
                    links[enum_id] = enum_target
                else:
                    links.setdefault(enum_id, enum_target)
    return links
