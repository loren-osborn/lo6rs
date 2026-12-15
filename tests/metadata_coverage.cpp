#include <lo6rs/color.hpp>
#include <lo6rs_example/legacy_geometry.hpp>
#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;

static void check(bool condition) {
    if (!condition)
        throw std::runtime_error("metadata coverage check failed");
}
template <class Action> static void rejects(Action action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected preservation rejection");
}
struct CPalette : CObject {
    CColor m_color;
    memory::Vector<CColor> m_colors;
    LO6RS_DECLARE_CLASS(CPalette, CObject);
};
LO6RS_BEGIN_CLASS(CPalette, "Palette")
LO6RS_PROPERTY(m_color, "Color", object_type<CColor>());
LO6RS_PROPERTY(m_colors, "Colors",
               sequence_type<CColor, memory::CAllocator<CColor>>(object_type<CColor>()));
LO6RS_END_CLASS()

struct CLegacyPalette : CObject {
    CColor m_color;
    LO6RS_DECLARE_CLASS(CLegacyPalette, CObject);
};
LO6RS_BEGIN_CLASS(CLegacyPalette, "Legacy palette")
LO6RS_PROPERTY(m_color, "Color", legacy_color_type());
LO6RS_END_CLASS()

static void check_label(const CColor& color) {
    check(color.dynamicProperties().size() == 1 && color.dynamicProperty("Label").m_tag == "text" &&
          color.dynamicProperty("Label").m_value.descriptor() ==
              dynamic_property_schema()->require("text").m_pType &&
          color.dynamicProperty("Label").m_value.get<std::string>() == "Sunset");
}

int main() {
    try {
        using Mode = DefaultSerializationTypes;
        CSerializationRegistry registry;
        CColor color{1, 2, 3, 4};
        auto compact_ptr = registry.select(color, Mode::WIRE);
        check(compact_ptr->metadataCoverage().m_dynamicProperties == DynamicPropertyCoverage::NONE);
        check(compact_ptr->metadataCoverage().m_retainedData == RetainedDataCoverage::NONE);
        check(registry.lookup(Mode::WIRE)->metadataCoverage().m_dynamicProperties ==
              DynamicPropertyCoverage::TAGGED_VOCABULARY);
        check(registry.lookup(Mode::TEXT)->metadataCoverage().m_retainedData ==
              RetainedDataCoverage::COMPATIBLE_PROVENANCE);
        check(registry.lookup(Mode::BINARY)->metadataCoverage().m_retainedData ==
              RetainedDataCoverage::COMPATIBLE_PROVENANCE);
        check(registry.lookup(Mode::WIRE)->metadataCoverage().m_retainedData ==
              RetainedDataCoverage::NONE);
        // A packed document still has a dynamic section but not opaque replay.
        auto packed = CCompiledBinaryFormat(CBinaryConfiguration::packed());
        check(packed.metadataCoverage().m_dynamicProperties ==
              DynamicPropertyCoverage::TAGGED_VOCABULARY);
        check(packed.metadataCoverage().m_retainedData == RetainedDataCoverage::NONE);
        const auto golden = color.serialize(Mode::WIRE);
        configure_dynamic_properties({{"text", string_type()}, {"int", integer_type<int>(0, 10)}});
        // Native dictionary opaque replay is not supported with dynamic mode enabled.
        check(registry.lookup(Mode::BINARY)->metadataCoverage().m_retainedData ==
              RetainedDataCoverage::NONE);
        // A schema being enabled does not change a fixed representation's coverage.
        check(color.serialize(Mode::WIRE) == golden);
        color.addDynamicProperty("Label", "text", std::string("Sunset"));
        for (unsigned int mode : {Mode::TEXT, Mode::BINARY, Mode::WIRE}) {
            auto plan_ptr = registry.select(color, mode);
            const auto bytes = CColor(9, 8, 7, 6).serialize(mode);
            if (mode == Mode::TEXT) {
                check(plan_ptr->metadataCoverage().m_dynamicProperties ==
                      DynamicPropertyCoverage::TAGGED_VOCABULARY);
                auto decorated = color.serialize(mode, registry);
                CColor target;
                std::istringstream input(decorated + "!");
                target.deserialize(input, decorated.size(), mode, registry);
                check(target == color && input.get() == '!');
                check_label(target);
                std::istringstream absent(bytes + "!");
                target.deserialize(absent, bytes.size(), mode, registry);
                check(target == CColor(9, 8, 7, 6) && target.dynamicProperties().empty() &&
                      absent.get() == '!');
            } else {
                check(plan_ptr->metadataCoverage().m_dynamicProperties ==
                      DynamicPropertyCoverage::NONE);
                rejects([&] { (void)color.serialize(mode, registry); });
                std::istringstream input(bytes + "!");
                rejects([&] { color.deserialize(input, bytes.size(), mode, registry); });
                check(input.tellg() == 0 && color == CColor(1, 2, 3, 4));
            }
            check_label(color);
            // Explicit ordinary reflection, not fallback, preserves the extra information.
            registry.registerOrdinaryClassMode(mode, CColor::GetStaticClassInfo());
            check(registry.select(color, mode)->metadataCoverage().m_dynamicProperties ==
                  DynamicPropertyCoverage::TAGGED_VOCABULARY);
            const auto full = color.serialize(mode, registry);
            CColor target;
            std::istringstream valid(full + "!");
            target.deserialize(valid, full.size(), mode, registry);
            check(target == color && valid.get() == '!');
            check_label(target);
            if (mode == Mode::TEXT) {
                auto malformed = full;
                const auto tag = malformed.find("\"text\"");
                check(tag != std::string::npos);
                malformed.replace(tag, 6, "\"unknown-tag\"");
                std::istringstream invalid(malformed);
                rejects([&] { target.deserialize(invalid, malformed.size(), mode, registry); });
                check(target == color);
                check_label(target);
            }
            registry.removeClassMode(mode, CColor::GetStaticClassInfo());
        }
        // An external class schema does not remove the tagged dynamic section.
        const auto packed_bytes = packed.encodeObject(color);
        CColor packed_target;
        std::istringstream packed_in(packed_bytes);
        packed.readObject(packed_in, packed_bytes.size(), packed_target);
        check(packed_target == color);
        check_label(packed_target);
        CReflectedRecordLayout bgra(CColor::GetStaticClassInfo());
        check(bgra.metadataCoverage().m_dynamicProperties == DynamicPropertyCoverage::NONE);
        auto byte =
            record_integer<std::uint8_t>(fixed_width_integer(1, StreamByteOrder::BIG_ENDIAN_ORDER));
        bgra.value("m_b", byte).value("m_g", byte).value("m_r", byte).value("m_a", byte);
        registry.registerClassLayout(Mode::WIRE, bgra);
        rejects([&] { (void)color.serialize(Mode::WIRE, registry); });
        const auto child_ptr = registry.selectInlineLayout(CColor{}, Mode::WIRE);
        CReflectedRecordLayout layout(CPalette::GetStaticClassInfo());
        layout.inlineObject<CColor>("m_color", *child_ptr)
            .inlineObjects<CColor, memory::CAllocator<CColor>>(
                "m_colors", counted_collection(varuint_index()), *child_ptr);
        CPalette palette;
        palette.m_color = color;
        rejects([&] { (void)layout.encodeObject(palette); });
        palette.m_color = CColor{};
        palette.m_colors.push_back(color);
        rejects([&] { (void)layout.encodeObject(palette); });
        palette.m_colors.clear();
        const auto bytes = layout.encodeObject(palette);
        palette.m_colors.push_back(color);
        std::istringstream input(bytes);
        rejects([&] { layout.readObject(input, bytes.size(), palette); });
        check(input.tellg() == 0 && palette.m_colors.size() == 1);
        check_label(palette.m_colors.front());
        // Conventional traversal still retains nested dynamic properties.
        for (unsigned int mode : {Mode::TEXT, Mode::BINARY, Mode::WIRE}) {
            auto plan_ptr = registry.lookup(mode);
            std::ostringstream out;
            plan_ptr->writeTree(out, palette);
            std::istringstream in(out.str());
            auto target_ptr = plan_ptr->readTree(in);
            const auto& target = dynamic_cast<const CPalette&>(*target_ptr);
            check(target.m_colors.size() == 1);
            check_label(target.m_colors.front());
            std::ostringstream graph_out;
            plan_ptr->writeGraph(graph_out, palette);
            std::istringstream graph_in(graph_out.str());
            const auto graph = plan_ptr->readGraph(graph_in);
            const auto& graph_root = dynamic_cast<const CPalette&>(graph.root());
            check(graph_root.m_colors.size() == 1);
            check_label(graph_root.m_colors.front());
            // The legacy array descriptor cannot preserve dynamic properties.
            CLegacyPalette legacy;
            legacy.m_color = color;
            std::ostringstream destination;
            destination << "prefix";
            rejects([&] { plan_ptr->writeTree(destination, legacy); });
            check(destination.str() == "prefix");
            rejects([&] { plan_ptr->writeGraph(destination, legacy); });
            check(destination.str() == "prefix");
            // Check the compatibility descriptor's direct read as well.
            CLegacyPalette undecorated;
            auto legacy_bytes = plan_ptr->encodeObject(undecorated);
            std::istringstream legacy_in(legacy_bytes);
            rejects([&] { plan_ptr->readObject(legacy_in, legacy_bytes.size(), legacy); });
            check_label(legacy.m_color);
        }
        CColor retained;
        retained.replaceGenericData(std::make_unique<CGenericData>());
        rejects([&] { (void)compact_ptr->encodeObject(retained); });
        std::cout << "metadata coverage passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
