#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct CSample : CObject {
    int m_value{};
    LO6RS_DECLARE_CLASS(CSample, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CSample, CUnknownSample, "UnknownSample", "Unknown Sample")
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
struct CWorld : CObject {
    std::shared_ptr<CObject> m_pBroad;
    std::shared_ptr<CSample> m_pNarrow;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "World")
LO6RS_PROPERTY_NAMED(m_pBroad, "broad", "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pNarrow, "narrow", "Narrow", shared_object_type<CSample>());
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
static std::uint8_t& version(const CContext& c) {
    auto state_ptr = memory::any_cast<std::shared_ptr<std::uint8_t>>(&c.formatState());
    if (!state_ptr || !*state_ptr)
        throw CLegacyException("missing staged schema context");
    return **state_ptr;
}
static std::uint8_t slot(std::string_view id) {
    if (id.empty())
        return 0;
    if (!id.starts_with("slot/"))
        throw CLegacyException("invalid slot id");
    unsigned n = 0;
    auto parsed = std::from_chars(id.data() + 5, id.data() + id.size(), n);
    if (parsed.ec != std::errc{} || parsed.ptr != id.data() + id.size() || !n || n > 255)
        throw CLegacyException("invalid slot");
    return static_cast<std::uint8_t>(n);
}
static std::string logical_slot(std::uint8_t n) {
    return n ? "slot/" + std::to_string(n) : std::string{};
}
// Test-only decoder with a historical alternate prefix. It also accepts a
// deliberately lossy prefix so complete decoding cannot serve as the proof.
class CAlternateStringCandidate final : public CNativeTypeBase<std::string> {
public:
    memory::any readDefault(std::istream& in, const CFormat& f, const CContext& c) const override {
        auto value =
            memory::any_cast<std::string>(CNativeTypeBase<std::string>::readDefault(in, f, c));
        if (!value.empty() && (value.front() == '~' || value.front() == '!'))
            value.erase(0, 1);
        return value;
    }
};
bool CStagedFramed::candidateValueEquivalent(const CRuntimeValue& value, std::string_view source,
                                             std::string_view witness, const CContext& c) {
    if (dynamic_cast<const CAlternateStringCandidate*>(&value.type()) && version(c) != 3)
        return false;
    if (source == witness)
        return true;
    if (!dynamic_cast<const CAlternateStringCandidate*>(&value.type()))
        return false;
    return source == blob("~" + value.get<std::string>()) &&
           witness == blob(value.get<std::string>());
}
static void candidate_contract_test() {
    auto candidate_ptr = make_type<CAlternateStringCandidate>();
    CContext c;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_bPromoteUnknownProperties = true;
    unsigned calls = 0;
    c.policy().m_unknownPropertyCandidates = [&](const auto&, const auto&, const auto&) {
        ++calls;
        return memory::Vector<TypePtr>{candidate_ptr};
    };
    auto test = [&](const CFormat& f, const CContext& options, const std::string& input,
                    bool promoted_bool) {
        CSample target;
        auto bytes = object(field("Value", blob(le32(7))) + field("Extra", blob(input)));
        std::istringstream in(bytes);
        read_object(in, target, f, options);
        const auto& property = target.genericProperties()[0];
        LO6RS_TEST_CHECK(static_cast<bool>(property.m_pPromoted) == promoted_bool);
        LO6RS_TEST_CHECK(
            static_cast<bool>(
                target.genericData()->m_pUnknownDefinitions->find("Extra")->m_pSuggestedType) ==
            promoted_bool);
        LO6RS_TEST_CHECK(property.m_value.render() == blob(input));
        if (promoted_bool)
            LO6RS_TEST_CHECK(property.m_pPromoted->get<std::string>() == "value");
        std::ostringstream out;
        write_object(out, target, f, options);
        LO6RS_TEST_CHECK(out.str() == bytes);
    };
    const auto& incomplete = format<CFramedCompleteOnly>();
    LO6RS_TEST_CHECK(incomplete.m_pCompleteGenericValue && !incomplete.m_pCandidateValueEquivalent);
    test(incomplete, c, "value", false);
    LO6RS_TEST_CHECK(calls == 0);
    test(format<CFramed>(), c, "value", true);
    test(format<CFramed>(), c, "~value", false);
    c.formatState() = std::make_shared<std::uint8_t>(std::uint8_t{3});
    test(format<CStagedFramed>(), c, "~value", true);
    test(format<CStagedFramed>(), c, "!value", false);
    // The proof may reject even byte-identical encodings in a different context.
    *memory::any_cast<std::shared_ptr<std::uint8_t>>(c.formatState()) = 4;
    test(format<CStagedFramed>(), c, "value", false);
}
std::string CStagedFramed::graphAllocateIdentity(const CObject&, std::size_t index,
                                                 const CContext&) {
    if (index > 124)
        throw CLegacyException("slot limit");
    return logical_slot(static_cast<std::uint8_t>(7 + 2 * index));
}
void CStagedFramed::graphReferenceWrite(std::ostream& s, std::string_view identity,
                                        const CContext&) {
    scalarWrite<std::uint8_t>(s, slot(identity));
}
std::string CStagedFramed::graphReferenceRead(std::istream& s, const CContext&) {
    return logical_slot(scalarRead<std::uint8_t>(s));
}
std::string CStagedFramed::opaqueContextKey(const CContext& c) {
    return std::string(1, static_cast<char>(version(c)));
}
void CStagedFramed::graphEnvelopeWrite(std::ostream& s, std::span<const CInlineGraphRecord> records,
                                       const CContext& c) {
    if (records.empty() || records.size() > 255)
        throw CLegacyException("record count");
    detail::put(s, 'Q');
    detail::put(s, static_cast<char>(version(c)));
    detail::put(s, static_cast<char>(records.size()));
    for (auto i = records.rbegin(); i != records.rend(); ++i)
        CBinary::stringWrite(s, i->m_body);
    for (auto i = records.rbegin(); i != records.rend(); ++i) {
        CBinary::stringWrite(s, i->m_reference.m_name);
        detail::put(s, static_cast<char>(slot(i->m_reference.m_identity)));
    }
}
memory::Vector<CInlineGraphRecord> CStagedFramed::graphEnvelopeRead(std::istream& s,
                                                                    const CContext& c) {
    if (detail::get(s) != 'Q')
        throw CLegacyException("bad staged header");
    version(c) = static_cast<std::uint8_t>(detail::get(s));
    auto count = static_cast<std::uint8_t>(detail::get(s));
    if (!count || count > c.limits().m_maxCollection)
        throw CLegacyException("record count");
    memory::Vector<CInlineGraphRecord> records(count);
    for (auto i = records.rbegin(); i != records.rend(); ++i)
        i->m_body = CBinary::stringRead(s, c.limits().m_maxGraphBytes);
    for (auto i = records.rbegin(); i != records.rend(); ++i)
        i->m_reference = {CBinary::stringRead(s, c.limits().m_maxString),
                          logical_slot(static_cast<std::uint8_t>(detail::get(s)))};
    return records;
}
static void staged_recovery_test() {
    const auto& f = format<CStagedFramed>();
    auto ref = [](char n) { return blob(std::string(1, n)); };
    auto body = [&](int n, std::string extra) {
        return object(field("Value", blob(le32(n))) + field("Opaque", blob(extra)));
    };
    auto sized = [](const std::string& v) {
        return le32(static_cast<std::uint32_t>(v.size())) + v;
    };
    const auto root =
        object(field("Broad", ref(9)) + field("Narrow", ref(11)) + field("Hidden", ref(13)));
    const auto leaf = object(field("Value", blob(le32(15))));
    const auto bytes = std::string("Q\x03\x04", 3) + sized(leaf) + sized(body(2, "xyz")) +
                       sized(body(1, "abc")) + sized(root) + sized("Sample") + '\x0d' +
                       sized("Missing") + '\x0b' + sized("Missing") + '\x09' + sized("World") +
                       '\x07';
    CContext c;
    auto schema_ptr = std::make_shared<std::uint8_t>(std::uint8_t{0});
    c.formatState() = schema_ptr;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
    c.policy().m_bPromoteUnknownProperties = true;
    c.policy().m_unknownPropertyCandidates = [](const auto&, const CUnknownProperty& p,
                                                const auto&) {
        return p.m_name == "Opaque" ? memory::Vector<TypePtr>{string_type()}
                                    : memory::Vector<TypePtr>{};
    };
    auto load = [&](const std::string& input, const CContext& options) {
        std::istringstream in(input);
        return read_graph(in, f, options);
    };
    auto graph = load(bytes, c);
    LO6RS_TEST_CHECK(*schema_ptr == 3 && graph.size() == 4 && graph.identity(3) == "slot/13");
    auto& world = dynamic_cast<CWorld&>(graph.root());
    LO6RS_TEST_CHECK(dynamic_cast<CUnknownSample&>(*world.m_pBroad).m_value == 1 &&
                     world.m_pNarrow->m_value == 2);
    LO6RS_TEST_CHECK(graph.unknownClasses().size() == 1);
    LO6RS_TEST_CHECK(graph.unknownClasses()[0]->m_pDefinitions->m_instanceCount == 2);
    LO6RS_TEST_CHECK(dynamic_cast<CSample&>(graph.at(3)).m_value == 15);
    LO6RS_TEST_CHECK(world.genericProperties()[0].m_value.render() == ref(13));
    LO6RS_TEST_CHECK(world.m_pBroad->genericProperties()[0].m_pPromoted->get<std::string>() ==
                     "abc");
    auto output = [&](const CContext& options) {
        std::ostringstream out;
        write_graph(out, graph, f, options);
        return out.str();
    };
    LO6RS_TEST_CHECK(output(c) == bytes);
    // Original graph identity context is mandatory, as is the physical schema
    // context in which the opaque bytes were captured.
    auto rejects = [](auto action) {
        try {
            action();
        } catch (const CLegacyException&) {
            return;
        }
        throw std::runtime_error("expected rejection");
    };
    rejects([&] {
        std::ostringstream out;
        write_graph(out, world, f, c);
    });
    *schema_ptr = 4;
    rejects([&] { (void)output(c); });
    auto property = reflected_property(CObjectView(*world.m_pBroad), "Opaque");
    rejects([&] { property.assign(std::string("changed"), c); });
    LO6RS_TEST_CHECK(memory::any_cast<std::string>(property.boxed()) == "abc");
    *schema_ptr = 3;
    editor::CSession session;
    session.select(*world.m_pBroad);
    session.formatState() = schema_ptr;
    session.editPromoted("Opaque", std::string("new"));
    LO6RS_TEST_CHECK(output(c) != bytes);
    LO6RS_TEST_CHECK(session.undo() && output(c) == bytes);
    LO6RS_TEST_CHECK(session.redo() && memory::any_cast<std::string>(property.boxed()) == "new");
    LO6RS_TEST_CHECK(session.undo() && output(c) == bytes);
    CContext absent = c;
    absent.formatState().reset();
    rejects([&] { (void)output(absent); });
    // A malformed slot, truncation and strict policy still fail.
    auto invalid = bytes;
    invalid[invalid.find(ref(9)) + ref(9).size() - 1] = 99;
    rejects([&] { (void)load(invalid, c); });
    rejects([&] { (void)load(bytes.substr(0, bytes.size() - 1), c); });
    auto strict = c;
    strict.policy().m_unknownClasses = UnknownClassPolicy::REJECT;
    rejects([&] { (void)load(bytes, strict); });
}
int main() {
    try {
        staged_recovery_test();
        candidate_contract_test();
        const std::string opaque1{"\0\n\xf1\xf3\xff", 5};
        const std::string opaque2{"\xf5\0\r\x20", 4};
        auto bytes = object(
            field("Classes",
                  sequence({blob("World"), blob("Missing"), blob("Missing"), blob("Sample")})) +
            field("Objects",
                  sequence(
                      {object(field("Broad", blob("2")) + field("Narrow", blob("3"))),
                       object(field("Value", blob(le32(4))) + field("Opaque", blob(opaque1))),
                       object(field("Value", blob(le32(9))) + field("Opaque", blob(opaque2))),
                       object(field("Value", blob(le32(7))) + field("Opaque", blob("native")))})));
        CContext c;
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        auto integer_ptr = integer_type<int>();
        auto string_ptr = string_type();
        c.policy().m_unknownPropertyCandidates = [&](const CUnknownPropertySet&,
                                                     const CUnknownProperty&, const CFormat&) {
            return memory::Vector<TypePtr>{integer_ptr, string_ptr};
        };
        auto load = [&](const std::string& input, const CContext& options,
                        const CFormat& codec = format<CFramed>()) {
            std::istringstream stream(input);
            return read_graph(stream, codec, options);
        };
        auto graph = load(bytes, c);
        auto& world = dynamic_cast<CWorld&>(graph.root());
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownSample&>(*world.m_pBroad).m_value == 4);
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownSample&>(*world.m_pNarrow).m_value == 9);
        LO6RS_TEST_CHECK(graph.unknownClasses().size() == 1);
        auto a_ptr = world.m_pBroad->genericData(), b_ptr = world.m_pNarrow->genericData();
        LO6RS_TEST_CHECK(a_ptr->m_pUnknownClass == b_ptr->m_pUnknownClass);
        LO6RS_TEST_CHECK(&a_ptr->m_pUnknownClass->nativeBase() == &CSample::GetStaticClassInfo());
        LO6RS_TEST_CHECK(a_ptr->m_pUnknownDefinitions->find("Opaque")->m_observedInstances == 2);
        LO6RS_TEST_CHECK(a_ptr->m_pUnknownDefinitions->find("Opaque")->m_pSuggestedType ==
                         string_ptr);
        LO6RS_TEST_CHECK(a_ptr->m_properties[0].m_value.render() == blob(opaque1));
        LO6RS_TEST_CHECK(b_ptr->m_properties[0].m_value.render() == blob(opaque2));
        LO6RS_TEST_CHECK(graph.at(3).genericData()->m_pUnknownDefinitions !=
                         a_ptr->m_pUnknownDefinitions);
        std::ostringstream out;
        write_graph(out, graph, format<CFramed>(), c);
        LO6RS_TEST_CHECK(out.str() == bytes);
        auto promoting = c;
        promoting.policy().m_bPromoteUnknownProperties = true;
        auto typed = load(bytes, promoting);
        LO6RS_TEST_CHECK(typed.at(1).genericProperties()[0].m_pPromoted->get<std::string>() ==
                         opaque1);
        LO6RS_TEST_CHECK(typed.at(2).genericProperties()[0].m_pPromoted->get<std::string>() ==
                         opaque2);
        std::ostringstream original;
        write_graph(original, typed, format<CFramed>(), promoting);
        LO6RS_TEST_CHECK(original.str() == bytes);
        editor::CSession session;
        session.select(typed.at(1));
        const std::string new_value{"\0\xf3new", 5};
        session.editPromoted("Opaque", new_value);
        LO6RS_TEST_CHECK(typed.at(1).genericProperties()[0].m_pPromoted->get<std::string>() ==
                         new_value);
        auto expected = bytes;
        expected.replace(expected.find(blob(opaque1)), blob(opaque1).size(), blob(new_value));
        std::ostringstream edited;
        write_graph(edited, typed, format<CFramed>(), promoting);
        LO6RS_TEST_CHECK(edited.str() == expected);
        auto reconstructed = load(edited.str(), promoting);
        LO6RS_TEST_CHECK(
            reconstructed.at(1).genericProperties()[0].m_pPromoted->get<std::string>() ==
            new_value);
        LO6RS_TEST_CHECK(session.undo());
        std::ostringstream undone;
        write_graph(undone, typed, format<CFramed>(), promoting);
        LO6RS_TEST_CHECK(undone.str() == bytes);
        LO6RS_TEST_CHECK(session.redo());
        LO6RS_TEST_CHECK(typed.at(1).genericProperties()[0].m_pPromoted->get<std::string>() ==
                         new_value);
        auto rejects = [&](const std::string& input, const CContext& options) {
            try {
                (void)load(input, options);
            } catch (const CLegacyException&) {
                return;
            }
            throw std::runtime_error("expected framed rejection");
        };
        rejects(bytes, CContext{});
        rejects(bytes.substr(0, bytes.size() - 1), c);
        auto poisoned = bytes;
        auto at = poisoned.find(blob(opaque1));
        LO6RS_TEST_CHECK(at != std::string::npos);
        poisoned.replace(at + 1, 4, le32(UINT32_MAX));
        rejects(poisoned, c);
        auto limited = c;
        limited.limits().m_maxGraphBytes = bytes.size() - 1;
        rejects(bytes, limited);
        std::ostringstream unsupported;
        bool rejected_bool = false;
        try {
            write_graph(unsupported, graph, format<CBinary>(), c);
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && unsupported.str().empty());
        // No complete-value contract means no inference callbacks. Without a
        // structural scan, conflicting placeholder populations are rejected;
        // an explicit common base hint enables safe preservation.
        LO6RS_TEST_CHECK(!format<CFramedOpaqueOnly>().m_pCompleteGenericValue);
        auto opaque = c;
        opaque.policy().m_unknownPropertyCandidates =
            [](const CUnknownPropertySet&, const CUnknownProperty&,
               const CFormat&) -> memory::Vector<TypePtr> {
            throw std::runtime_error("unexpected inference callback");
        };
        rejected_bool = false;
        try {
            (void)load(bytes, opaque, format<CFramedOpaqueOnly>());
        } catch (const CLegacyException& error) {
            rejected_bool =
                std::string_view(error.what()).find("inconsistent unknown class population") !=
                std::string_view::npos;
        }
        LO6RS_TEST_CHECK(rejected_bool);
        opaque.policy().m_unknownBaseFor = [](std::string_view name) -> const CClassInfo* {
            return name == "Missing" ? &CSample::GetStaticClassInfo() : nullptr;
        };
        auto opaque_graph = load(bytes, opaque, format<CFramedOpaqueOnly>());
        LO6RS_TEST_CHECK(opaque_graph.unknownClasses().size() == 1);
        LO6RS_TEST_CHECK(
            !opaque_graph.unknownClasses()[0]->m_pDefinitions->find("Opaque")->m_pSuggestedType);
        std::ostringstream opaque_out;
        write_graph(opaque_out, opaque_graph, format<CFramedOpaqueOnly>(), opaque);
        LO6RS_TEST_CHECK(opaque_out.str() == bytes);
        std::cout << "consumer framed binary recovery PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
