#!/usr/bin/env python3
"""Converter contract using small synthetic Doxygen XML, not actual API output."""
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import unittest
import xml.etree.ElementTree as ET

SCRIPT = Path(__file__).resolve().parents[2] / "tools/scripts/doxygen-markdown.py"

INDEX = '''<doxygenindex>
 <compound refid="classlo6rs_1_1Example" kind="class"><name>lo6rs::Example</name></compound>
 <compound refid="namespacelo6rs" kind="namespace"><name>lo6rs</name></compound>
 <compound refid="example_8hpp" kind="file"><name>example.hpp</name></compound>
</doxygenindex>'''

CLASS = '''<doxygen><compounddef id="classlo6rs_1_1Example" kind="class">
 <compoundname>lo6rs::Example</compoundname>
 <templateparamlist><param><type>class</type><declname>T</declname><defval>int</defval></param></templateparamlist>
 <briefdescription><para>Example &lt;T&gt; with <computeroutput>value</computeroutput>.</para></briefdescription>
 <detaileddescription><para>Use <ref refid="namespacelo6rs_1afunction">create</ref>.
 <ref refid="missing_external">Other API</ref>.
 <ref refid="classlo6rs_1_1Example_1a_enum_1a_choice">Choice</ref>.</para></detaileddescription>
 <sectiondef kind="public-func">
 <memberdef kind="function" id="classlo6rs_1_1Example_1a_get" prot="public">
 <definition>T lo6rs::Example&lt; T &gt;::get</definition><argsstring>() const</argsstring><name>get</name>
 <briefdescription><para>Return <bold>current</bold> value.</para></briefdescription>
 <detaileddescription><para><programlisting><codeline><highlight class="normal">a.get();<sp/>// demo</highlight></codeline></programlisting></para></detaileddescription>
 <location file="include/lo6rs/example.hpp" line="5"/>
 </memberdef>
 <memberdef kind="function" id="classlo6rs_1_1Example_1a_get2" prot="public">
 <definition>T lo6rs::Example&lt; T &gt;::get</definition><argsstring>(int n) const</argsstring><name>get</name>
 <detaileddescription><para><parameterlist kind="param"><parameteritem><parameternamelist><parametername>n</parametername></parameternamelist><parameterdescription><para>Input value.</para></parameterdescription></parameteritem></parameterlist></para></detaileddescription>
 <location file="include/lo6rs/example.hpp" line="6"/>
 </memberdef>
 <memberdef kind="enum" strong="yes" id="classlo6rs_1_1Example_1a_enum" prot="public">
 <name>Mode</name><enumvalue id="classlo6rs_1_1Example_1a_enum_1a_choice"><name>Choice</name><initializer>= 1</initializer><briefdescription><para>A choice.</para></briefdescription></enumvalue>
 </memberdef>
 <memberdef kind="variable" id="classlo6rs_1_1Example_1asecret" prot="private"><name>secret</name></memberdef>
 </sectiondef><location file="include/lo6rs/example.hpp" line="1"/>
</compounddef></doxygen>'''

MEMBER = '''<memberdef kind="function" id="namespacelo6rs_1afunction" prot="public">
 <definition>void lo6rs::create</definition><argsstring>()</argsstring><name>create</name>
 <briefdescription><para>See <ref refid="classlo6rs_1_1Example">Example</ref>.</para></briefdescription>
 <location file="include/lo6rs/example.hpp" line="9"/>
</memberdef>'''


class ReferenceTests(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(prefix="lo6rs reference ")
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.xml = self.root / "xml"
        self.xml.mkdir()
        self.out = self.root / "docs/api"
        header = self.root / "include/lo6rs/example.hpp"
        header.parent.mkdir(parents=True)
        header.write_text("// fixture\n", encoding="utf-8")
        guide = self.root / "docs/index.md"
        guide.parent.mkdir(parents=True)
        guide.write_text("# Manual guides\n", encoding="utf-8")
        self.write("index", INDEX)
        # Exercise both absolute and relative source locations.
        self.write("classlo6rs_1_1Example", CLASS.replace('file="include/lo6rs/example.hpp" line="1"',
                                                          f'file="{header}" line="1"'))
        self.write("namespacelo6rs", '<doxygen><compounddef id="namespacelo6rs" kind="namespace">'
                   '<compoundname>lo6rs</compoundname><sectiondef>' + MEMBER + '</sectiondef></compounddef></doxygen>')
        self.write("example_8hpp", '<doxygen><compounddef id="example_8hpp" kind="file">'
                   '<compoundname>example.hpp</compoundname><innerclass refid="classlo6rs_1_1Example">lo6rs::Example</innerclass>'
                   '<sectiondef>' + MEMBER + '</sectiondef><location file="include/lo6rs/example.hpp"/></compounddef></doxygen>')

    def write(self, identity, content):
        (self.xml / (identity + ".xml")).write_text(content, encoding="utf-8")

    def generate(self, success=True):
        result = subprocess.run([sys.executable, "-B", "-S", str(SCRIPT), "--xml", str(self.xml),
                                 "--output", str(self.out), "--source-root", str(self.root)],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode == 0, success, result.stderr)
        return result

    def snapshot(self):
        return {p.name: p.read_bytes() for p in self.out.iterdir()}

    def test_reference_and_navigation(self):
        self.generate()
        pages = self.snapshot()
        self.assertEqual(set(pages), {"README.md", "classlo6rs_1_1Example.md", "namespacelo6rs.md", "example_8hpp.md"})
        self.assertIn(b"[User and developer guides](../index.md)", pages["README.md"])
        cls = pages["classlo6rs_1_1Example.md"].decode()
        self.assertIn("template <class T = int>", cls)
        self.assertIn("Example &lt;T&gt; with `value`", cls)
        self.assertIn("**current**", cls)
        self.assertIn("a.get(); // demo", cls)
        self.assertIn("get(int n) const", cls)
        self.assertIn('name="classlo6rs_1_1Example_1a_get2"', cls)
        self.assertIn("[create](namespacelo6rs.md#namespacelo6rs_1afunction)", cls)
        self.assertIn("../../include/lo6rs/example.hpp#L5", cls)
        self.assertIn("Input value.", cls)
        self.assertIn("enum class Mode { Choice = 1 }", cls)
        self.assertIn('[Choice](classlo6rs_1_1Example.md#classlo6rs_1_1Example_1a_enum_1a_choice)', cls)
        self.assertIn('name="classlo6rs_1_1Example_1a_enum_1a_choice"', cls)
        self.assertNotIn("secret", cls)
        self.assertNotIn("Doxygen reused member IDs on this page", cls)
        self.assertNotIn("missing_external.md", cls)
        self.assertNotIn(str(self.root), cls)
        self.assertIn(b"classlo6rs_1_1Example.md", pages["example_8hpp.md"])
        # Reordering index XML does not change the Markdown bytes.
        index = ET.fromstring(INDEX)
        index[:] = reversed(list(index))
        self.write("index", ET.tostring(index, encoding="unicode"))
        self.generate()
        self.assertEqual(self.snapshot(), pages)

    def test_whitespace_and_parameter_rendering(self):
        doc = ET.fromstring(CLASS)
        member = doc.find("compounddef/sectiondef/memberdef")
        member.find("definition").text = "T get = \n  T{}"
        detail = member.find("detaileddescription")
        detail.clear()
        detail.append(ET.fromstring('''<para>First line<linebreak/>Second line.&#32;
<parameterlist kind="param">
 <parameteritem><parameternamelist><parametername>n</parametername></parameternamelist>
 <parameterdescription><para>Input value.</para><para>Another paragraph.</para></parameterdescription></parameteritem>
 <parameteritem><parameternamelist><parametername>x</parametername><parametername>y</parametername></parameternamelist>
 <parameterdescription><para>Coordinates.</para></parameterdescription></parameteritem>
</parameterlist></para>'''))
        self.write("classlo6rs_1_1Example", ET.tostring(doc, encoding="unicode"))
        self.generate()
        page = (self.out / "classlo6rs_1_1Example.md").read_text()
        self.assertIn("T get =\n  T{}", page)
        self.assertIn("First line" + chr(92) + "\nSecond line.", page)
        self.assertIn("`n`: Input value.\n\nAnother paragraph.", page)
        self.assertIn("`x`, `y`: Coordinates.", page)
        for data in self.snapshot().values():
            self.assertTrue(all(line == line.rstrip(b" \t") for line in data.splitlines()))
            self.assertTrue(data.endswith(b"\n"))
            self.assertFalse(data.endswith(b"\n\n"))

    def test_exception_availability_note_is_rendered(self):
        doc = ET.fromstring(CLASS)
        member = doc.find("compounddef/sectiondef/memberdef")
        ET.SubElement(ET.SubElement(member.find("detaileddescription"), "para"),
                      "simplesect", kind="note").append(ET.fromstring(
                          "<para>Availability: requires compiler exception support "
                          "(LO6RS_HAS_EXCEPTIONS).</para>"))
        self.write("classlo6rs_1_1Example", ET.tostring(doc, encoding="unicode"))
        self.generate()
        page = (self.out / "classlo6rs_1_1Example.md").read_text()
        self.assertIn("**Note:** Availability: requires compiler exception support", page)
        self.assertIn("LO6RS\\_HAS\\_EXCEPTIONS", page)

    def test_repeated_member_ids_preserve_constrained_codec_declarations(self):
        # Doxygen 1.18 reported this ID twice for the two Codec<T,F>
        # partial specializations in formats/value_codecs.hpp.
        compound = "structlo6rs_1_1serialization_1_1_codec_3_01_t_00_01_f_01_4"
        identity = compound + "_1a260f718368faa8c1f2beeec58f9d32d4"
        index = ET.fromstring(INDEX)
        ET.SubElement(index, "compound", refid=compound, kind="struct")
        self.write("index", ET.tostring(index, encoding="unicode"))
        self.write(compound, f'''<doxygen><compounddef id="{compound}" kind="struct">
          <compoundname>lo6rs::serialization::Codec&lt; T, F &gt;</compoundname>
          <briefdescription><para>See <ref refid="{identity}">read</ref>.</para></briefdescription>
          <sectiondef><memberdef kind="function" id="{identity}">
            <name>read</name><definition>static T read</definition><argsstring>(std::istream&amp; s)</argsstring>
            <requiresclause>std::integral&lt;T&gt;</requiresclause>
            <location file="include/lo6rs/example.hpp" line="19"/>
          </memberdef></sectiondef>
          <sectiondef><memberdef kind="function" id="{identity}">
            <name>read</name><definition>static T read</definition><argsstring>(std::istream&amp; s)</argsstring>
            <requiresclause>std::is_enum_v&lt;T&gt;</requiresclause>
            <location file="include/lo6rs/example.hpp" line="148"/>
          </memberdef></sectiondef>
          <location file="include/lo6rs/example.hpp" line="19"/>
        </compounddef></doxygen>''')
        self.generate()
        page = (self.out / (compound + ".md")).read_text()
        self.assertEqual(page.count("### read\n"), 2)
        self.assertIn("Doxygen reused member IDs on this page", page)
        self.assertIn("requires std::integral<T>", page)
        self.assertIn("requires std::is_enum_v<T>", page)
        self.assertIn(f'name="{identity}"', page)
        self.assertIn(f'name="{identity}-2"', page)
        self.assertIn(f"[read]({compound}.md#{identity})", page)
        self.assertIn("example.hpp#L19", page)
        self.assertIn("example.hpp#L148", page)
        before = self.snapshot()
        self.generate()
        self.assertEqual(before, self.snapshot())

    def test_repeated_enum_ids_and_reserved_anchor_suffix(self):
        compound = "classlo6rs_1_1Example"
        identity = compound + "_1a_enum"
        enum_id = identity + "_1a_choice"
        doc = ET.fromstring(CLASS)
        section = doc.find("compounddef/sectiondef")
        enum = section.find("memberdef[@kind='enum']")
        section.append(ET.fromstring(ET.tostring(enum)))
        # A real XML ID must not be displaced by a synthetic collision suffix.
        ET.SubElement(section, "memberdef", kind="variable", id=identity + "-2")
        self.write(compound, ET.tostring(doc, encoding="unicode"))
        self.generate()
        page = (self.out / (compound + ".md")).read_text()
        anchors = re.findall(r'<a name="([^"]+)"></a>', page)
        self.assertEqual(len(anchors), len(set(anchors)))
        for anchor in (identity, identity + "-2", identity + "-3", enum_id, enum_id + "-2"):
            self.assertIn(anchor, anchors)
        self.assertIn(f"[Choice]({compound}.md#{enum_id})", page)

    def test_invalid_member_id_still_rejected(self):
        self.generate()
        before = self.snapshot()
        self.write("classlo6rs_1_1Example", CLASS.replace('id="classlo6rs_1_1Example_1a_get"', 'id="../bad"'))
        self.assertIn("invalid Doxygen reference ID", self.generate(success=False).stderr)
        self.assertEqual(before, self.snapshot())

    def test_stale_generated_page_is_removed(self):
        self.generate()
        stale = self.out / "old.md"
        stale.write_bytes((self.out / "README.md").read_bytes())
        self.generate()
        self.assertFalse(stale.exists())

    @unittest.skipUnless(shutil.which("cmake"), "CMake is required for target integration")
    def test_rebuild_cleans_doxygen_output_and_preserves_handwritten_files(self):
        # Exercise the actual developer CMake targets in an isolated source/build
        # tree. Python acts as a stand-in generator that deliberately leaves old
        # files in place; no installed Doxygen or Git checkout is needed.
        project = SCRIPT.parents[2]
        module = project / "cmake/lo6rs-doxygen.cmake"
        shutil.copytree(SCRIPT.parent, self.root / "tools/scripts")
        (self.root / "Doxyfile").write_text('''from atexit import register
from pathlib import Path
import shutil
import sys

if Path("fail-generation").exists():
    sys.exit(1)

# The production CMake module appends OUTPUT_DIRECTORY and STRIP_FROM_PATH
# assignments. Read those values after the generated file has executed.
@register
def generate():
    output = Path(OUTPUT_DIRECTORY)
    (output / "html").mkdir(parents=True, exist_ok=True)
    (output / "html/index.html").write_text("new HTML", encoding="utf-8")
    shutil.copytree("xml", output / "xml", dirs_exist_ok=True)
''', encoding="utf-8")
        (self.root / "FindDoxygen.cmake").write_text(
            f'set(DOXYGEN_FOUND TRUE)\nset(DOXYGEN_EXECUTABLE "{Path(sys.executable).as_posix()}")\n',
            encoding="utf-8")
        (self.root / "FindPython3.cmake").write_text(
            f'set(Python3_Interpreter_FOUND TRUE)\nset(Python3_EXECUTABLE "{Path(sys.executable).as_posix()}")\n',
            encoding="utf-8")
        (self.root / "CMakeLists.txt").write_text(
            'cmake_minimum_required(VERSION 3.20)\nproject(reference_fixture LANGUAGES NONE)\n'
            'list(PREPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}")\n'
            'set(ilcpl_standalone ON)\nset(lo6rs_testing OFF)\n'
            f'include("{module.as_posix()}")\n', encoding="utf-8")
        build = self.root / "build with spaces"
        output = build / "doxygen"
        configured = subprocess.run(["cmake", "-S", str(self.root), "-B", str(build)],
                                    capture_output=True, text=True)
        self.assertEqual(configured.returncode, 0, configured.stdout + configured.stderr)

        def rebuild(target, success=True):
            result = subprocess.run(["cmake", "--build", str(build), "--target", target],
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode == 0, success, result.stdout + result.stderr)

        def add_stale_files():
            stale = [output / "obsolete.txt", output / "html/removed.html",
                     output / "html/search/removed.js", output / "xml/removed.xml"]
            for path in stale:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("stale", encoding="utf-8")
            return stale

        rebuild("doxygen-markdown")
        self.assertTrue((output / "html/index.html").is_file())
        self.assertTrue((output / "xml/index.xml").is_file())
        before = self.snapshot()
        self.assertIn("README.md", before)
        guide = self.root / "docs/index.md"
        manual = guide.read_bytes()
        neighbor = build / "unrelated.txt"
        neighbor.write_text("keep", encoding="utf-8")

        stale = add_stale_files()
        rebuild("doxygen")
        self.assertTrue(all(not path.exists() for path in stale))
        self.assertEqual(before, self.snapshot())
        self.assertTrue((output / "html/index.html").is_file())
        self.assertTrue((output / "xml/index.xml").is_file())

        stale = add_stale_files()
        (self.out / "removed.md").write_bytes(before["README.md"])
        rebuild("doxygen-markdown")
        self.assertTrue(all(not path.exists() for path in stale))
        self.assertEqual(before, self.snapshot())
        self.assertEqual(manual, guide.read_bytes())
        self.assertEqual("keep", neighbor.read_text(encoding="utf-8"))

        # A failed extraction must not feed stale XML to the converter or
        # destroy the last successfully generated Markdown reference.
        stale = add_stale_files()
        (self.root / "fail-generation").touch()
        rebuild("doxygen-markdown", success=False)
        self.assertTrue(all(not path.exists() for path in stale))
        self.assertFalse((output / "xml/index.xml").exists())
        self.assertEqual(before, self.snapshot())
        self.assertEqual(manual, guide.read_bytes())
        self.assertEqual("keep", neighbor.read_text(encoding="utf-8"))

    def test_refuse_manual_file_and_preserve_reference(self):
        self.generate()
        (self.out / "notes.md").write_text("Hand-written notes", encoding="utf-8")
        before = self.snapshot()
        result = self.generate(success=False)
        self.assertIn("non-generated entry", result.stderr)
        self.assertEqual(self.snapshot(), before)

    def test_malformed_xml_and_missing_compound_preserve_reference(self):
        self.generate()
        before = self.snapshot()
        self.write("classlo6rs_1_1Example", "<doxygen>")
        self.generate(success=False)
        self.assertEqual(self.snapshot(), before)
        (self.xml / "classlo6rs_1_1Example.xml").unlink()
        self.generate(success=False)
        self.assertEqual(self.snapshot(), before)

    def test_invalid_reference_id(self):
        self.write("index", INDEX.replace("classlo6rs_1_1Example", "../outside"))
        self.assertIn("invalid Doxygen reference ID", self.generate(success=False).stderr)
        self.assertFalse(self.out.exists())

    def test_unrelated_compounds_do_not_enter_index(self):
        index = INDEX.replace("</doxygenindex>", '<compound refid="other" kind="file"><name>other.hpp</name></compound></doxygenindex>')
        self.write("index", index)
        self.write("other", '<doxygen><compounddef id="other" kind="file"><compoundname>other.hpp</compoundname><location file="/external/private.hpp"/></compounddef></doxygen>')
        self.generate()
        self.assertNotIn("other.md", self.snapshot())


if __name__ == "__main__":
    unittest.main()
