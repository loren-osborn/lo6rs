#!/usr/bin/env python3
"""Regression tests for Doxygen native declarations and availability checks."""
import importlib.util
from pathlib import Path
import tempfile
import unittest
import xml.etree.ElementTree as ET

SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/check-doxygen-api.py"
SPEC = importlib.util.spec_from_file_location("check_doxygen_api", SCRIPT)
CHECK = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(CHECK)


class ApiTests(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory()
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.file = "include/lo6rs/example.hpp"
        path = self.root / self.file
        path.parent.mkdir(parents=True)
        path.write_text("    LO6RS_DECLARE_CLASS(Example, CObject);\n"
                        "    /// @exceptionsonly\n"
                        "    void legacy();\n"
                        "    /// @throwingoptin\n"
                        "    void optin();\n", encoding="utf-8")
        self.full = {}
        for name, static, const, virt in (
            ("GetStaticClassInfo", "yes", "no", "non-virtual"),
            ("GetClassInfo", "no", "yes", "virtual"),
            ("nativeAddress", "no", "yes", "virtual"),
            ("nativeExactClass", "no", "yes", "virtual"),
        ):
            member = ET.Element("memberdef", kind="function", prot="public",
                                static=static, const=const, virt=virt)
            ET.SubElement(member, "name").text = name
            ET.SubElement(member, "qualifiedname").text = "lo6rs::Example::" + name
            self.full[self.file, 1, name] = member
        for line, name, tag in ((3, "legacy", "exceptionsonly"), (5, "optin", "throwingoptin")):
            member = ET.Element("memberdef", kind="function")
            ET.SubElement(member, "name").text = name
            note = ET.SubElement(ET.SubElement(member, "detaileddescription"), "simplesect", kind="note")
            ET.SubElement(note, "para").text = CHECK.NOTES[tag]
            self.full[self.file, line, name] = member

    def test_valid_api_in_all_profiles(self):
        without_propagation = {key: node for key, node in self.full.items() if key[2] != "optin"}
        without_exceptions = {key: node for key, node in self.full.items()
                              if key[2] not in ("legacy", "optin")}
        self.assertEqual(CHECK.validate_macros(self.root, self.full), (1, []))
        self.assertEqual(CHECK.validate_availability(
            self.root, self.full, without_propagation, without_exceptions), (2, []))

    def test_multiline_macro_location(self):
        path = self.root / self.file
        path.write_text(path.read_text(encoding="utf-8").replace(
            "Example, CObject", "Example,\n        CObject"), encoding="utf-8")
        full = {(file, 2 if line == 1 else line + 1, identity): node
                for (file, line, identity), node in self.full.items()}
        self.assertEqual(CHECK.validate_macros(self.root, full), (1, []))

    def test_incorrect_static_or_missing_accessor(self):
        self.full[self.file, 1, "GetClassInfo"].set("const", "no")
        del self.full[self.file, 1, "GetStaticClassInfo"]
        _, errors = CHECK.validate_macros(self.root, self.full)
        self.assertEqual(len(errors), 2)
        self.assertTrue(any("GetStaticClassInfo" in error for error in errors))
        self.assertTrue(any("GetClassInfo" in error for error in errors))

    def test_missing_availability_note(self):
        self.full[self.file, 3, "legacy"].find("detaileddescription").clear()
        _, errors = CHECK.validate_availability(self.root, self.full)
        self.assertTrue(any("only 0 of 1" in error for error in errors))

    def test_wrong_profile(self):
        _, errors = CHECK.validate_availability(self.root, self.full, self.full, self.full)
        self.assertTrue(any("exception-disabled API" in error for error in errors))
        self.assertTrue(any("incorrect opt-in availability" in error for error in errors))

    def test_reused_member_id_keeps_both_locations(self):
        xml = self.root / "xml"
        xml.mkdir()
        (xml / "index.xml").write_text("<doxygenindex/>", encoding="utf-8")
        (xml / "example.xml").write_text(
            '<doxygen><compounddef><sectiondef>'
            f'<memberdef id="same"><location file="{self.file}" line="3"/></memberdef>'
            f'<memberdef id="same"><location file="{self.file}" line="5"/></memberdef>'
            '</sectiondef></compounddef></doxygen>', encoding="utf-8")
        self.assertEqual(len(CHECK.read_xml(xml, self.root)), 2)

    def test_reject_missing_xml(self):
        with self.assertRaisesRegex(ValueError, "missing Doxygen index"):
            CHECK.read_xml(self.root, self.root)


if __name__ == "__main__":
    unittest.main()
