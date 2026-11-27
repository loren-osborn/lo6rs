#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct Sample : CObject {
    int value{};
    LO6RS_DECLARE_CLASS(Sample, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Sample, UnknownSample, "Unknown Sample")
LO6RS_BEGIN_CLASS(Sample, "Sample")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
struct World : CObject {
    std::shared_ptr<CObject> broad;
    std::shared_ptr<Sample> narrow;
    LO6RS_DECLARE_CLASS(World, CObject);
};
LO6RS_BEGIN_CLASS(World, "World")
LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow, "Narrow", shared_object_type<Sample>());
LO6RS_END_CLASS()

// Independent fixture assembly; deliberately not the test format's writer.
static std::string le32(std::uint32_t value) {
    std::string bytes;
    for (unsigned i = 0; i < 4; ++i)
        bytes += static_cast<char>((value >> (8 * i)) & 255);
    return bytes;
}
static std::string blob(const std::string& value) {
    return '\xf5' + le32(static_cast<std::uint32_t>(value.size())) + value;
}
static std::string field(const std::string& name, const std::string& value) {
    return '\xf2' + le32(static_cast<std::uint32_t>(name.size())) + name + value;
}
static std::string object(const std::string& fields) {
    return '\xf1' + fields + '\xf3';
}
static std::string sequence(std::initializer_list<std::string> values) {
    auto bytes = '\xf4' + le32(static_cast<std::uint32_t>(values.size()));
    for (auto& value : values)
        bytes += value;
    return bytes;
}
int main() {
    try {
        const std::string opaque1{"\0\n\xf1\xf3\xff", 5};
        const std::string opaque2{"\xf5\0\r\x20", 4};
        auto bytes = object(field("Classes", sequence({blob("World"), blob("Missing"),
                                                       blob("Missing"), blob("Sample")})) +
                            field("Objects", sequence({
                                object(field("Broad", blob("2")) + field("Narrow", blob("3"))),
                                object(field("Value", blob(le32(4))) + field("Opaque", blob(opaque1))),
                                object(field("Value", blob(le32(9))) + field("Opaque", blob(opaque2))),
                                object(field("Value", blob(le32(7))) + field("Opaque", blob("native")))})));
        Context c;
        c.unknown_classes = UnknownClassPolicy::preserve;
        c.unknown_fields = UnknownFieldPolicy::preserve;
        auto integer = integer_type<int>();
        auto string = string_type();
        c.unknown_property_candidates = [&](const CUnknownPropertySet&,
                                            const CUnknownProperty&, const Format&) {
            return memory::Vector<TypePtr>{integer, string};
        };
        auto load = [&](const std::string& input, const Context& options,
                        const Format& codec = format<Framed>()) {
            std::istringstream stream(input);
            return read_graph(stream, codec, options);
        };
        auto graph = load(bytes, c);
        auto& world = dynamic_cast<World&>(graph.root());
        CHECK(dynamic_cast<UnknownSample&>(*world.broad).value == 4);
        CHECK(dynamic_cast<UnknownSample&>(*world.narrow).value == 9);
        CHECK(graph.unknown_classes().size() == 1);
        auto a = world.broad->generic_data(), b = world.narrow->generic_data();
        CHECK(a->unknown_class == b->unknown_class);
        CHECK(&a->unknown_class->native_base() == &Sample::static_class_info());
        CHECK(a->unknown_definitions->find("Opaque")->observed_instances == 2);
        CHECK(a->unknown_definitions->find("Opaque")->suggested_type == string);
        CHECK(a->properties[0].value.render() == blob(opaque1));
        CHECK(b->properties[0].value.render() == blob(opaque2));
        CHECK(graph.at(3).generic_data()->unknown_definitions != a->unknown_definitions);
        std::ostringstream out;
        write_graph(out, graph, format<Framed>(), c);
        CHECK(out.str() == bytes);
        auto promoting = c;
        promoting.promote_unknown_properties = true;
        auto typed = load(bytes, promoting);
        CHECK(typed.at(1).generic_properties()[0].promoted->get<std::string>() == opaque1);
        CHECK(typed.at(2).generic_properties()[0].promoted->get<std::string>() == opaque2);
        std::ostringstream original;
        write_graph(original, typed, format<Framed>(), promoting);
        CHECK(original.str() == bytes);
        editor::Session session;
        session.select(typed.at(1));
        const std::string new_value{"\0\xf3new", 5};
        session.edit_promoted("Opaque", new_value);
        CHECK(typed.at(1).generic_properties()[0].promoted->get<std::string>() == new_value);
        auto expected = bytes;
        expected.replace(expected.find(blob(opaque1)), blob(opaque1).size(), blob(new_value));
        std::ostringstream edited;
        write_graph(edited, typed, format<Framed>(), promoting);
        CHECK(edited.str() == expected);
        auto reconstructed = load(edited.str(), promoting);
        CHECK(reconstructed.at(1).generic_properties()[0].promoted->get<std::string>() == new_value);
        CHECK(session.undo());
        std::ostringstream undone;
        write_graph(undone, typed, format<Framed>(), promoting);
        CHECK(undone.str() == bytes);
        CHECK(session.redo());
        CHECK(typed.at(1).generic_properties()[0].promoted->get<std::string>() == new_value);
        auto rejects = [&](const std::string& input, const Context& options) {
            try {
                (void)load(input, options);
            } catch (const Error&) {
                return;
            }
            throw std::runtime_error("expected framed rejection");
        };
        rejects(bytes, Context{});
        rejects(bytes.substr(0, bytes.size() - 1), c);
        auto poisoned = bytes;
        auto at = poisoned.find(blob(opaque1));
        CHECK(at != std::string::npos);
        poisoned.replace(at + 1, 4, le32(UINT32_MAX));
        rejects(poisoned, c);
        auto limited = c;
        limited.max_graph_bytes = bytes.size() - 1;
        rejects(bytes, limited);
        std::ostringstream unsupported;
        bool rejected = false;
        try {
            write_graph(unsupported, graph, format<Binary>(), c);
        } catch (const Error&) {
            rejected = true;
        }
        CHECK(rejected && unsupported.str().empty());
        // No complete-value contract means no inference callbacks. Without a
        // structural scan, conflicting placeholder populations are rejected;
        // an explicit common base hint enables safe preservation.
        CHECK(!format<FramedOpaqueOnly>().complete_generic_value);
        auto opaque = c;
        opaque.unknown_property_candidates = [](const CUnknownPropertySet&,
                                                  const CUnknownProperty&, const Format&)
            -> memory::Vector<TypePtr> {
            throw std::runtime_error("unexpected inference callback");
        };
        rejected = false;
        try {
            (void)load(bytes, opaque, format<FramedOpaqueOnly>());
        } catch (const Error& error) {
            rejected = std::string_view(error.what()).find("inconsistent unknown class population") !=
                       std::string_view::npos;
        }
        CHECK(rejected);
        opaque.unknown_base_for = [](std::string_view name) -> const CClassInfo* {
            return name == "Missing" ? &Sample::static_class_info() : nullptr;
        };
        auto opaque_graph = load(bytes, opaque, format<FramedOpaqueOnly>());
        CHECK(opaque_graph.unknown_classes().size() == 1);
        CHECK(!opaque_graph.unknown_classes()[0]->definitions->find("Opaque")->suggested_type);
        std::ostringstream opaque_out;
        write_graph(opaque_out, opaque_graph, format<FramedOpaqueOnly>(), opaque);
        CHECK(opaque_out.str() == bytes);
        std::cout << "consumer framed binary recovery PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
