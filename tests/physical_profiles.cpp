#include <lo6rs/physical_profiles.hpp>
#include <lo6rs/binary/schema_fingerprints.hpp>
#include <iostream>
#include <sstream>

using namespace lo6rs;
using namespace lo6rs::serialization;
namespace {
void check(bool condition_bool, const char* message_ptr) {
    if (!condition_bool)
        throw std::runtime_error(message_ptr);
}
template <class F> void rejects(F&& action) {
    try {
        action();
    } catch (const CLegacyException&) {
        return;
    }
    throw std::runtime_error("expected physical profile rejection");
}
struct CPhysicalFixture : CObject {
    std::string m_name = "wire;name";
    std::vector<int> m_values{1, -256, 100000};
    CPhysicalFixture* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CPhysicalFixture, CObject);
};
LO6RS_BEGIN_CLASS(CPhysicalFixture, "Physical Fixture")
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_PROPERTY_NAMED(m_values, "values", "Values", sequence_type(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CPhysicalFixture>());
LO6RS_END_CLASS()

struct CFloatingProfileFixture : CObject {
    float m_single = -0.0f;
    double m_double = 1.25;
    int m_integer = -17;
    CFloatingProfileFixture* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CFloatingProfileFixture, CObject);
};
LO6RS_BEGIN_CLASS(CFloatingProfileFixture, "Floating Profile Fixture")
LO6RS_PROPERTY_NAMED(m_single, "single", "Single", float_type<float>());
LO6RS_PROPERTY_NAMED(m_double, "double", "Double", float_type<double>());
LO6RS_PROPERTY_NAMED(m_integer, "integer", "Integer", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CFloatingProfileFixture>());
LO6RS_END_CLASS()

struct CBooleanProfileFixture : CObject {
    bool m_enabled = true;
    bool m_finished = false;
    int m_integer = -17;
    CBooleanProfileFixture* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CBooleanProfileFixture, CObject);
};
LO6RS_BEGIN_CLASS(CBooleanProfileFixture, "Boolean Profile Fixture")
LO6RS_PROPERTY_NAMED(m_enabled, "enabled", "Enabled", boolean_type());
LO6RS_PROPERTY_NAMED(m_finished, "finished", "Finished", boolean_type());
LO6RS_PROPERTY_NAMED(m_integer, "integer", "Integer", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CBooleanProfileFixture>());
LO6RS_END_CLASS()

std::string graph_bytes(const CPreparedSerializationPlan& format, const CObject& root) {
    std::ostringstream out;
    format.writeGraph(out, root);
    return out.str();
}
void check_graph(const CPreparedSerializationPlan& format, const std::string& bytes) {
    std::istringstream input(bytes);
    auto graph = format.readGraphStrict(input);
    const auto& root = dynamic_cast<const CPhysicalFixture&>(graph.root());
    check(root.m_name == "wire;name" && root.m_values == std::vector<int>({1, -256, 100000}) &&
              root.m_pNext && root.m_pNext->m_pNext == &root,
          "profile graph round trip failed");
}
void reader_knowledge() {
    const CKnowledgeFact schema{{KnowledgeKind::CLASS_SCHEMA, "document classes"},
                                KnowledgeFidelity::EXACT};
    const CKnowledgeFact keys{{KnowledgeKind::ORDERED_KEYS, "document classes"},
                              KnowledgeFidelity::EXACT};
    const CKnowledgeFact strings{{KnowledgeKind::STRING_DICTIONARY, "document strings"},
                                 KnowledgeFidelity::EXACT};
    CPhysicalComponentRegistry registry;
    check(registry.tryAddComponent("custom.crc", crc32_digest()).hasValue(), "new digest");
    check(registry.tryAddComponent("custom.crc", crc32_digest()).encounteredError(), "duplicate");
    check(registry.tryAddComponent("lo6rs.bad", crc32_digest()).encounteredError(), "reserved");
    check(registry.tryAddComponent("bad id", crc32_digest()).encounteredError(), "bad id");
    check(registry.tryResolve<CStreamDigest>("custom.crc").hasValue(), "lookup");
    check(registry.tryResolve<CStreamIntegerCodec>("custom.crc").encounteredError(), "family");
    check(registry.tryResolve<CStreamDigest>("missing").encounteredError(), "missing");
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    check(registry.tryPrepareBase(profile).hasValue(), "valid base");
    auto invalid = profile;
    invalid.m_version = 2;
    check(registry.tryPrepareBase(invalid).encounteredError(), "version");
    invalid = profile;
    invalid.m_base = "unknown";
    check(registry.tryPrepareBase(invalid).encounteredError(), "unknown base");
    invalid = profile;
    invalid.m_bindings = {{"binary.layout", "a"}, {"binary.layout", "b"}};
    check(registry.tryPrepareBase(invalid).encounteredError(), "duplicate slot");
    invalid.m_bindings.pop_back();
    invalid.m_base = "lo6rs.text.v1";
    check(registry.tryPrepareBase(invalid).encounteredError(), "wrong base for layout");
    CContext base_limits;
    base_limits.limits().m_maxString = 1;
    check(registry.tryPrepareBase(profile, base_limits).encounteredError(), "base string budget");
    check(registry.tryConfigureProfile(profile).hasValue(), "valid configuration");
    invalid = profile;
    invalid.m_bindings = {{"unknown.slot", "custom.crc"}};
    check(registry.tryConfigureProfile(invalid).encounteredError(), "unsupported slot");
    invalid.m_bindings = {{"integer", "custom.crc"}};
    check(registry.tryConfigureProfile(invalid).encounteredError(), "wrong component family");
    invalid.m_bindings = {{"schema.digest.class", "missing"}};
    check(registry.tryConfigureProfile(invalid).encounteredError(), "missing component");
    invalid.m_bindings = {{"schema.digest.class", "custom.crc"}};
    check(registry.tryConfigureProfile(invalid).hasValue(), "resolved digest");
    const auto embedded = registry.compile(profile).readerKnowledge();
    check(embedded.has_value(), "Binary knowledge contract absent");
    const auto supplied = embedded->analyze({});
    check(supplied.complete() && supplied.has(schema) && supplied.has(keys) &&
              supplied.has(strings),
          "embedded schema and strings not supplied");
    check(supplied.m_executable == std::vector<std::string>{"strings", "classes", "objects"},
          "embedded knowledge order");
    profile.m_base = "lo6rs.packed.v1";
    const auto external = registry.compile(profile).readerKnowledge();
    const auto missing = external->analyze({});
    check(!missing.complete() && missing.m_unresolved == std::vector<CKnowledgeFact>{schema},
          "external schema incorrectly supplied");
    check(external->analyze({schema}).complete(), "external schema did not resolve ordered keys");
    check(!external->analyze({keys}).complete(), "keys alone replaced class schema");
    profile.m_base = "lo6rs.text.v1";
    check(!registry.compile(profile).readerKnowledge(), "unsupported Text contract advertised");
    profile.m_base = "lo6rs.wire.v1";
    check(!registry.compile(profile).readerKnowledge(), "unsupported Wire contract advertised");
    auto versioned = CBinaryConfiguration::packed();
    versioned.m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    versioned.m_classVersions.emplace("Player", 1);
    const auto version_plan = CCompiledBinaryFormat(versioned).readerKnowledge();
    const auto verified = version_plan.analyze({schema});
    check(verified.complete() &&
              verified.m_verifiable ==
                  std::vector<CKnowledgeKey>{{KnowledgeKind::CLASS_VERSION, "document classes"}},
          "class version evidence misclassified");
    check(!version_plan.analyze({}).complete(), "version number supplied schema");
}
// The digest policy itself is ordinary reflected profile data; loading the
// profile through another format does not apply it to the bootstrap stream.
void reflected_digest_profiles() {
    CPhysicalComponentRegistry registry;
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_bindings = {{"schema.digest.dictionary", "lo6rs.crc32-iso-hdlc.v1"},
                          {"schema.digest.class", "lo6rs.crc32-iso-hdlc.v1"}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto prepared = registry.compile(profile);
    const auto bytes = graph_bytes(prepared, a);
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 2;
    direct.m_pClassDictionaryDigest = crc32_digest();
    direct.m_pClassDescriptionDigest = crc32_digest();
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected digest policy differs");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        check(graph_bytes(registry.compile(dynamic_cast<const CPhysicalProfile&>(restored.root())),
                          a) == bytes,
              "digest profile bootstrap changed bytes");
    }
    profile.m_bindings.front().m_component = "lo6rs.index.fixed32.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings.erase(profile.m_bindings.begin());
    profile.m_base = "lo6rs.external.v1";
    const auto external = registry.compile(profile);
    auto expected = CBinaryConfiguration::packed();
    expected.m_magic = "LO6B";
    expected.m_revision = 2;
    expected.m_sections = {BinarySection::CLASSES, BinarySection::OBJECTS};
    expected.m_pClassDescriptionDigest = crc32_digest();
    const auto external_bytes = graph_bytes(external, a);
    check(external_bytes == graph_bytes(CPreparedSerializationPlan({expected}), a),
          "external reflected policy differs");
    check_graph(external, external_bytes);
    const auto analysis = external.readerKnowledge()->analyze({});
    check(!analysis.complete(), "external reflected digest supplied schema");
    profile.m_bindings.push_back({"schema.digest.dictionary", "lo6rs.crc32-iso-hdlc.v1"});
    rejects([&] { registry.compile(profile); });
}
// The portable records have a persistent identity and ordered property schema.
// Keep these contracts independent of the host's executable component registry.
void declaration_contracts() {
    const auto verify = [](const CClassInfo& cls, const CClassInfo& parent, std::string_view name,
                           std::initializer_list<std::string_view> properties) {
        check(cls.name().m_programmatic == name && cls.parent() == &parent,
              "physical declaration class identity changed");
        const auto actual = cls.properties();
        check(actual.size() == properties.size(), "physical declaration property count changed");
        std::size_t index = 0;
        for (auto property : properties)
            check(actual[index++]->name().m_programmatic == property,
                  "physical declaration property order changed");
        const auto object_ptr = cls.create();
        check(object_ptr && &object_ptr->GetClassInfo() == &cls,
              "physical declaration factory changed");
    };
    const auto& object = CObject::GetStaticClassInfo();
    verify(CPhysicalBinding::GetStaticClassInfo(), object, "lo6rs::serialization::CPhysicalBinding",
           {"slot", "component"});
    verify(CPhysicalProfile::GetStaticClassInfo(), object, "lo6rs::serialization::CPhysicalProfile",
           {"version", "base", "binaryRevision", "bindings", "extraSections", "sectionOrder"});
    const auto& component = CPhysicalComponentDefinition::GetStaticClassInfo();
    verify(component, object, "lo6rs::serialization::CPhysicalComponentDefinition", {"id"});
    verify(CPhysicalFixedIntegerDefinition::GetStaticClassInfo(), component,
           "lo6rs::serialization::CPhysicalFixedIntegerDefinition", {"id", "bytes", "order"});
    verify(CParameterizedPhysicalProfile::GetStaticClassInfo(), object,
           "lo6rs::serialization::CParameterizedPhysicalProfile",
           {"version", "profile", "definitions"});
}
void defaults() {
    CPhysicalComponentRegistry registry;
    CPhysicalFixture root, other;
    root.m_pNext = &other;
    other.m_pNext = &root;
    for (const auto& [base, configuration] :
         std::array{std::pair{"lo6rs.text.v1", CDocumentConfiguration::text()},
                    std::pair{"lo6rs.wire.v1", CDocumentConfiguration::wire()},
                    std::pair{"lo6rs.binary.v1", CDocumentConfiguration::binary()},
                    std::pair{"lo6rs.packed.v1", CDocumentConfiguration::packed()}}) {
        CPhysicalProfile profile;
        profile.m_base = base;
        const auto compiled = registry.compile(profile);
        const auto bytes = graph_bytes(compiled, root);
        check(bytes == graph_bytes(CPreparedSerializationPlan(configuration), root),
              "default profile changed bytes");
        check_graph(compiled, bytes);
    }
}
void reflected_self_describing_binary() {
    CPhysicalComponentRegistry registry;
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v2";
    CPhysicalFixture root, other;
    root.m_pNext = &other;
    other.m_pNext = &root;
    const auto expected = graph_bytes(
        CPreparedSerializationPlan(CDocumentConfiguration::selfDescribingBinary()), root);
    const auto prepared = registry.compile(profile);
    check(graph_bytes(prepared, root) == expected, "self-describing Binary base mismatch");
    check_graph(prepared, expected);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        const auto declaration = bootstrap_ptr->encodeObject(profile);
        CPhysicalProfile restored;
        std::istringstream in(declaration);
        bootstrap_ptr->readObjectStrict(in, declaration.size(), restored);
        check(graph_bytes(registry.compile(restored), root) == expected,
              "self-describing Binary profile bootstrap mismatch");
    }
    profile.m_binaryRevision = 1;
    rejects([&] { (void)registry.compile(profile); });
}
CPhysicalProfile customized() {
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_bindings = {{"string", "lo6rs.string.length-varuint.v1"},
                          {"string.class", "lo6rs.string.dictionary.v1"},
                          {"string.schema", "lo6rs.string.dictionary.v1"},
                          {"integer", "lo6rs.integer.zigzag.v1"},
                          {"index", "lo6rs.index.network32.v1"},
                          {"count", "lo6rs.index.fixed32.v1"},
                          {"field", "lo6rs.field.length-varuint.v1"},
                          {"collection", "example.marked.v1"}};
    profile.m_sectionOrder = {"objects", "classes", "strings"};
    return profile;
}
void transport() {
    CPhysicalComponentRegistry registry;
    registry.addComponent<CStreamCollectionCodec>("example.marked.v1",
                                                  marked_collection('B', 'I', 'E'));
    const auto profile = customized();
    CPhysicalFixture root, other;
    root.m_pNext = &other;
    other.m_pNext = &root;
    auto compiled = registry.compile(profile);
    auto bytes = graph_bytes(compiled, root);
    check(bytes != graph_bytes(default_stream_binary(), root), "custom encoding not applied");
    check_graph(compiled, bytes);
    // Compare against direct executable configuration, not just symmetric bugs.
    auto expected = CBinaryConfiguration::dictionary();
    expected.m_revision = 2;
    expected.m_valueComponents = CStreamValueConfiguration::wire();
    expected.m_valueComponents->bindString(StreamStringRole::CLASS_NAME, dictionary_string());
    expected.m_valueComponents->bindString(StreamStringRole::SCHEMA, dictionary_string());
    expected.m_pIndexComponent = network_index32();
    expected.m_pCountComponent = little_endian_index32();
    expected.m_pFieldComponent = length_framed_field(varuint_index());
    expected.m_pCollectionComponent = marked_collection('B', 'I', 'E');
    expected.m_sectionOrder = {"objects", "classes", "strings"};
    check(bytes == graph_bytes(CPreparedSerializationPlan({expected}), root),
          "declarative/direct mismatch");
    for (const auto* transport_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        auto wire = transport_ptr->encodeObject(profile);
        CPhysicalProfile restored;
        std::istringstream input(wire);
        transport_ptr->readObjectStrict(input, wire.size(), restored);
        check(graph_bytes(registry.compile(restored), root) == bytes,
              "profile transport changed encoding");
    }
    // Binding order is irrelevant: roles are independent slots.
    auto reordered = profile;
    std::reverse(reordered.m_bindings.begin(), reordered.m_bindings.end());
    check(graph_bytes(registry.compile(reordered), root) == bytes,
          "binding order affected encoding");
}
// A registered auxiliary section must keep its own state and dependency
// contract. The profile merely names it; the existing planner owns ordering.
class CMarkerSectionState final : public CStreamSectionState {
public:
    void write(std::ostream& out, const CContext&, const CStreamStringServices&) override {
        out.put('!');
    }
    void read(std::istream& in, const CContext&, const CStreamStringServices&) override {
        if (in.get() != '!')
            throw CLegacyException("invalid marker section");
    }
};
class CMarkerSection final : public CStreamSectionComponent {
    std::string m_name;
    memory::Vector<std::string> m_dependencies;

public:
    CMarkerSection(std::string name, memory::Vector<std::string> dependencies)
        : m_name(std::move(name)), m_dependencies(std::move(dependencies)) {}
    CStreamSectionSpec specification() const override {
        return {m_name, m_dependencies};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const override {
        return std::make_unique<CMarkerSectionState>();
    }
};
void sections() {
    CPhysicalComponentRegistry registry;
    registry.addComponent<CStreamSectionComponent>(
        "example.marker.v1",
        std::make_shared<CMarkerSection>("marker", memory::Vector<std::string>{"strings"}));
    registry.addComponent<CStreamSectionComponent>(
        "example.broken.v1",
        std::make_shared<CMarkerSection>("broken", memory::Vector<std::string>{"absent"}));
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_extraSections = {"example.marker.v1"};
    profile.m_sectionOrder = {"objects", "marker", "classes", "strings"};
    profile.m_bindings = {{"header", "lo6rs.header.binary.v1"}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto compiled = registry.compile(profile);
    const auto knowledge = compiled.readerKnowledge()->analyze({});
    check(knowledge.complete() && knowledge.m_executable.front() == "strings" &&
              knowledge.m_executable.back() == "objects" &&
              knowledge.has({{KnowledgeKind::SECTION_STATE, "marker"}, KnowledgeFidelity::EXACT}),
          "physical order confused with section knowledge dependencies");
    auto bytes = graph_bytes(compiled, a);
    check_graph(compiled, bytes);
    const auto declaration = default_stream_text().encodeObject(profile);
    CPhysicalProfile restored;
    std::istringstream declaration_input(declaration);
    default_stream_text().readObjectStrict(declaration_input, declaration.size(), restored);
    check(graph_bytes(registry.compile(restored), a) == bytes,
          "auxiliary section declaration was not preserved");
    CCompiledBinaryFormat physical(
        std::get<CBinaryConfiguration>(compiled.configuration().m_profile));
    std::istringstream input(bytes);
    auto info = physical.inspect(input);
    const CCompiledBinaryFormat native(CBinaryConfiguration::dictionary());
    std::istringstream native_input(graph_bytes(default_stream_binary(), a));
    const auto native_info = native.inspect(native_input);
    const auto crc = crc32_digest();
    const auto evidence =
        make_digest_evidence(*crc, canonical_class_dictionary(native_info.m_classes));
    check(verify_digest(*crc, evidence, canonical_class_dictionary(info.m_classes)) ==
              DigestVerification::MATCH,
          "physical section configuration changed semantic schema fingerprint");
    const auto offset = info.m_extraSectionOffsets.at("marker");
    check(info.m_sectionOffsets[2] < offset && offset < info.m_sectionOffsets[1],
          "declared physical section order lost");
    bytes.at(static_cast<std::size_t>(offset)) = '?';
    rejects([&] { check_graph(compiled, bytes); });
    profile.m_extraSections = {"example.broken.v1"};
    profile.m_sectionOrder.clear();
    rejects([&] { registry.compile(profile); });
    profile.m_extraSections = {"example.marker.v1", "example.marker.v1"};
    rejects([&] { registry.compile(profile); });
    profile.m_extraSections = {"lo6rs.header.binary.v1"};
    rejects([&] { registry.compile(profile); });
}
void stream_overrides() {
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    CPhysicalComponentRegistry registry;
    CPhysicalProfile text;
    text.m_bindings = {{"string.value", "lo6rs.string.hex-quoted.v1"},
                       {"collection", "lo6rs.collection.compact-text.v1"}};
    auto compiled_text = registry.compile(text);
    auto bytes = graph_bytes(compiled_text, a);
    check(bytes != graph_bytes(default_stream_text(), a), "Text bindings ignored");
    check_graph(compiled_text, bytes);
    CPhysicalProfile wire;
    wire.m_base = "lo6rs.wire.v1";
    wire.m_bindings = {{"string", "lo6rs.string.length32.v1"},
                       {"integer", "lo6rs.integer.fixed-le.v1"},
                       {"collection", "lo6rs.collection.counted32.v1"},
                       {"graph", "lo6rs.graph.framed-varuint.v1"}};
    auto compiled_wire = registry.compile(wire);
    bytes = graph_bytes(compiled_wire, a);
    check(bytes != graph_bytes(default_stream_wire(), a), "Wire bindings ignored");
    check_graph(compiled_wire, bytes);
    // Compiled formats own their shared component instances independently of
    // the registry, including application-specific parameterizations.
    auto detached = [&] {
        CPhysicalComponentRegistry local;
        local.addComponent<CStreamCollectionCodec>("example.marked.v1",
                                                   marked_collection('B', 'I', 'E'));
        return local.compile(customized());
    }();
    check_graph(detached, graph_bytes(detached, a));
}
void boolean_profiles() {
    CPhysicalComponentRegistry registry;
    CBooleanProfileFixture root;
    root.m_pNext = &root;
    CParameterizedPhysicalProfile declaration;
    auto boolean_ptr = std::make_shared<CPhysicalBooleanDefinition>();
    boolean_ptr->m_id = "example.boolean";
    boolean_ptr->m_integer = "lo6rs.integer.zigzag.v1";
    boolean_ptr->m_bytes = 1;
    boolean_ptr->m_falseBits = 7;
    boolean_ptr->m_trueBits = 9;
    declaration.m_definitions = {boolean_ptr};
    declaration.m_profile.m_bindings = {{"boolean", boolean_ptr->m_id}};
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    check(registry.tryValidateDefinitions(declaration).hasValue(), "valid definitions");
    boolean_ptr->m_integer = "missing";
    check(registry.tryValidateDefinitions(declaration).encounteredError(), "missing dependency");
    boolean_ptr->m_integer = boolean_ptr->m_id;
    check(registry.tryValidateDefinitions(declaration).encounteredError(), "self dependency");
    boolean_ptr->m_integer = "lo6rs.integer.zigzag.v1";
    check(registry.tryValidateDefinitions(declaration).hasValue(), "retry after failure");
    auto direct = CStreamConfiguration::native(StreamGrammar::WIRE);
    direct.m_values.m_pBooleans = integer_boolean(zigzag_integer(), 1, 7, 9);
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, root);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), root) &&
              bytes != graph_bytes(default_stream_wire(), root),
          "Boolean binding not applied");
    auto verify = [&](const CPreparedSerializationPlan& plan, const std::string& data) {
        std::istringstream input(data);
        auto graph = plan.readGraphStrict(input);
        const auto& result = dynamic_cast<const CBooleanProfileFixture&>(graph.root());
        check(result.m_enabled && !result.m_finished && result.m_integer == root.m_integer &&
                  result.m_pNext == &result,
              "Boolean graph round trip");
    };
    verify(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        const auto encoded = graph_bytes(*bootstrap_ptr, declaration);
        std::istringstream input(encoded);
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto plan =
            registry.compile(dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root()));
        check(graph_bytes(plan, root) == bytes, "Boolean profile bootstrap changed bytes");
        verify(plan, bytes);
    }
    boolean_ptr->m_trueBits = 11;
    check(graph_bytes(prepared, root) == bytes, "Boolean prepared plan changed");
    declaration.m_profile.m_base = "lo6rs.binary.v1";
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_binaryRevision = 2;
    const auto binary = registry.compile(declaration);
    verify(binary, graph_bytes(binary, root));
    boolean_ptr->m_integer = "lo6rs.integer.decimal.v1";
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_binaryRevision = 0;
    declaration.m_profile.m_base = "lo6rs.text.v1";
    const auto text = registry.compile(declaration);
    verify(text, graph_bytes(text, root));
    boolean_ptr->m_integer = "lo6rs.integer.fixed-le.v1";
    rejects([&] { registry.compile(declaration); });
    boolean_ptr->m_integer = "lo6rs.string.length32.v1";
    rejects([&] { registry.compile(declaration); });
    boolean_ptr->m_integer = "lo6rs.integer.decimal.v1";
    boolean_ptr->m_trueBits = boolean_ptr->m_falseBits;
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_bindings = {{"boolean", "lo6rs.integer.decimal.v1"}};
    boolean_ptr->m_trueBits = 9;
    rejects([&] { registry.compile(declaration); });
}
void floating_profiles() {
    CPhysicalComponentRegistry registry;
    CFloatingProfileFixture root;
    root.m_pNext = &root;
    auto direct = CStreamConfiguration::native(StreamGrammar::WIRE);
    direct.m_values.m_pFloatingBits = fixed_width_integer(8, StreamByteOrder::BIG_ENDIAN_ORDER);
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    declaration.m_profile.m_bindings = {{"floating.bits", "example.float.bits"}};
    auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
    integer_ptr->m_id = "example.float.bits";
    integer_ptr->m_bytes = 8;
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    declaration.m_definitions = {integer_ptr};
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, root);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), root) &&
              bytes != graph_bytes(default_stream_wire(), root),
          "floating binding not applied");
    auto verify = [&](const CPreparedSerializationPlan& plan, const std::string& data) {
        std::istringstream input(data);
        auto graph = plan.readGraphStrict(input);
        const auto& result = dynamic_cast<const CFloatingProfileFixture&>(graph.root());
        check(std::bit_cast<std::uint32_t>(result.m_single) == UINT32_C(0x80000000) &&
                  result.m_double == root.m_double && result.m_integer == root.m_integer &&
                  result.m_pNext == &result,
              "floating graph round trip");
    };
    verify(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        const auto encoded = graph_bytes(*bootstrap_ptr, declaration);
        std::istringstream input(encoded);
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& profile = dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
        const auto plan = registry.compile(profile);
        check(graph_bytes(plan, root) == bytes, "floating profile bootstrap changed bytes");
        verify(plan, bytes);
    }
    integer_ptr->m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    check(graph_bytes(prepared, root) == bytes, "floating prepared plan changed");
    auto binary = CPhysicalProfile{};
    binary.m_base = "lo6rs.binary.v1";
    binary.m_bindings = {{"floating.bits", "lo6rs.integer.zigzag.v1"}};
    rejects([&] { registry.compile(binary); });
    binary.m_binaryRevision = 2;
    const auto binary_plan = registry.compile(binary);
    verify(binary_plan, graph_bytes(binary_plan, root));
    auto text = CPhysicalProfile{};
    text.m_bindings = {{"floating.bits", "lo6rs.integer.fixed-le.v1"}};
    rejects([&] { registry.compile(text); });
    text.m_bindings = {{"floating.bits", "lo6rs.integer.base64-le.v1"}};
    const auto text_plan = registry.compile(text);
    verify(text_plan, graph_bytes(text_plan, root));
    text.m_bindings = {{"floating.bits", "lo6rs.string.length32.v1"}};
    rejects([&] { registry.compile(text); });
}
void base64_profiles() {
    CPhysicalComponentRegistry registry;
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    CPhysicalProfile text;
    text.m_bindings = {{"string.value", "lo6rs.string.base64-quoted.v1"},
                       {"integer", "lo6rs.integer.base64-le.v1"}};
    auto text_format = registry.compile(text);
    const auto bytes = graph_bytes(text_format, a);
    check(bytes.find("\"d2lyZTtuYW1l\"") != std::string::npos &&
              bytes.find("\"AQAAAA==\"") != std::string::npos,
          "Base64 value binding not applied");
    check_graph(text_format, bytes);
    const auto declaration = default_stream_text().encodeObject(text);
    CPhysicalProfile restored;
    std::istringstream declaration_input(declaration);
    default_stream_text().readObjectStrict(declaration_input, declaration.size(), restored);
    check(graph_bytes(registry.compile(restored), a) == bytes,
          "serialized Base64 profile changed its bindings");
    auto broken = bytes;
    broken.at(broken.find("d2lyZTtuYW1l")) = '?';
    rejects([&] { check_graph(text_format, broken); });
    auto packed = CPhysicalProfile{};
    packed.m_base = "lo6rs.packed.v1";
    packed.m_bindings = {{"field", "lo6rs.field.base64-quoted.v1"}};
    auto compiled = registry.compile(packed);
    auto direct = CBinaryConfiguration::packed();
    direct.m_pFieldComponent = base64_field(quoted_field());
    const auto packed_bytes = graph_bytes(compiled, a);
    check(packed_bytes !=
              graph_bytes(CPreparedSerializationPlan(CDocumentConfiguration::packed()), a),
          "Base64 field binding was ignored");
    check(packed_bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "Base64 field declaration differs from direct composition");
    check_graph(compiled, packed_bytes);
    // A complete independently configured dictionary Binary document is an
    // arbitrary payload, not a special case of the Base64 adapter.
    const auto frame_ptr = base64_field(quoted_field());
    const auto nested = graph_bytes(default_stream_binary(), a);
    std::stringstream envelope;
    frame_ptr->write(envelope, {}, [&](std::ostream& payload) {
        default_stream_binary().writeGraph(payload, a);
    });
    envelope << '!';
    check(envelope.str().front() == '"', "nested document was not framed as text");
    frame_ptr->read(envelope, {}, [&](std::istream& payload) {
        std::string decoded;
        for (auto ch = payload.rdbuf()->sbumpc(); ch != EOF; ch = payload.rdbuf()->sbumpc())
            decoded.push_back(static_cast<char>(ch));
        check(decoded == nested, "Base64 changed nested Binary representation");
        check_graph(default_stream_binary(), decoded);
    });
    check(envelope.get() == '!', "nested document crossed its physical boundary");
    // The outer frame does not change the nested document's schema or session.
    std::stringstream nested_read;
    frame_ptr->write(nested_read, {}, [&](std::ostream& payload) {
        default_stream_binary().writeGraph(payload, a);
    });
    frame_ptr->read(nested_read, {}, [&](std::istream& payload) {
        auto graph = default_stream_binary().readGraphStrict(payload);
        const auto& root = dynamic_cast<const CPhysicalFixture&>(graph.root());
        check(root.m_pNext && root.m_pNext->m_pNext == &root,
              "nested Binary graph identity was lost");
    });
}
// Parameter definitions are ordinary reflected data, not executable code or
// additions to the host registry. The legacy profile schema remains unchanged.
void parameterized_profiles() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    declaration.m_profile.m_bindings = {{"integer", "example.integer24.v1"}};
    auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
    integer_ptr->m_id = "example.integer24.v1";
    integer_ptr->m_bytes = 3;
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    declaration.m_definitions = {integer_ptr};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto direct = CStreamConfiguration::native(StreamGrammar::WIRE);
    direct.m_values.m_pIntegers = fixed_width_integer(3, StreamByteOrder::BIG_ENDIAN_ORDER);
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, a);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "parameterized encoding differs from direct configuration");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        const auto encoded = graph_bytes(*bootstrap_ptr, declaration);
        std::istringstream input(encoded);
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& profile = dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(profile), a) == bytes,
              "reflected parameters changed encoding after bootstrap round trip");
    }
    integer_ptr->m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    direct.m_values.m_pIntegers = fixed_width_integer(3, StreamByteOrder::LITTLE_ENDIAN_ORDER);
    check(graph_bytes(registry.compile(declaration), a) ==
              graph_bytes(CPreparedSerializationPlan({direct}), a),
          "editing parameters did not change the new plan");
    check(graph_bytes(prepared, a) == bytes, "editing declaration mutated active plan");
    rejects([&] { registry.compile(declaration.m_profile); });
    integer_ptr->m_bytes = 0;
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_bytes = 9;
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_bytes = 3;
    integer_ptr->m_order = static_cast<StreamByteOrder>(99);
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    integer_ptr->m_id = "lo6rs.integer.fixed-le.v1";
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_id = "bad id";
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_id = "example.integer24.v1";
    registry.addComponent<CStreamIntegerCodec>("example.host.v1", little_endian_integer());
    integer_ptr->m_id = "example.host.v1";
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_id = "example.integer24.v1";
    declaration.m_definitions.push_back(integer_ptr);
    rejects([&] { registry.compile(declaration); });
    declaration.m_definitions.back().reset();
    rejects([&] { registry.compile(declaration); });
    declaration.m_definitions.back() = std::make_shared<CPhysicalComponentDefinition>();
    rejects([&] { registry.compile(declaration); });
    declaration.m_definitions.pop_back();
    integer_ptr->replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { registry.compile(declaration); });
    integer_ptr->replaceGenericData(nullptr);
    declaration.m_version = 2;
    rejects([&] { registry.compile(declaration); });
    declaration.m_version = 1;
    CContext limits;
    limits.limits().m_maxCollection = 0;
    rejects([&] { registry.compile(declaration, limits); });
    limits = {};
    limits.limits().m_maxString = 2;
    rejects([&] { registry.compile(declaration, limits); });
    declaration.m_profile.m_bindings = {{"string", "example.integer24.v1"}};
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_base = "lo6rs.text.v1";
    declaration.m_profile.m_bindings = {{"integer", "example.integer24.v1"}};
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    check(graph_bytes(registry.compile(declaration), a) == bytes,
          "failed preparation mutated registry or declaration");
}
// An application-owned definition uses the same registration mechanism as
// built-in definitions. Its dependency is deliberately declared by name.
struct CTestFieldDefinition final : CPhysicalComponentDefinition {
    std::string m_inner;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CTestFieldDefinition, CPhysicalComponentDefinition);
};
LO6RS_BEGIN_CLASS_NAMED(CTestFieldDefinition, "test::CTestFieldDefinition", "Test Field Definition")
LO6RS_PROPERTY_NAMED(m_inner, "inner", "Inner", string_type());
LO6RS_END_CLASS()
void checked_component_factories() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
    integer_ptr->m_id = "checked.integer";
    integer_ptr->m_bytes = 0;
    declaration.m_definitions = {integer_ptr};
    check(registry.tryConfigureProfile(declaration).encounteredError(),
          "invalid checked byte width");
    integer_ptr->m_bytes = 4;
    integer_ptr->m_order = static_cast<StreamByteOrder>(99);
    check(registry.tryConfigureProfile(declaration).encounteredError(), "invalid checked order");
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    check(registry.tryConfigureProfile(declaration).hasValue(), "valid checked integer");
    check(registry.tryResolve<CStreamIntegerCodec>(integer_ptr->m_id).encounteredError(),
          "private definitions must not mutate registry");
    check(tryBase128Integer(static_cast<StreamByteOrder>(99)).encounteredError(),
          "invalid base128 integer order");
    check(tryBase128Index(static_cast<StreamByteOrder>(99)).encounteredError(),
          "invalid base128 index order");
    check(
        tryUnicodeLengthString({}, StreamCharacterEncoding::UTF8, StreamCharacterLengthUnit::BYTES)
            .encounteredError(),
        "missing Unicode length");
    auto delimiter_ptr = std::make_shared<CPhysicalDelimitedFieldDefinition>();
    delimiter_ptr->m_id = "checked.delimiter";
    delimiter_ptr->m_escape = 256;
    declaration.m_definitions = {delimiter_ptr};
    check(registry.tryConfigureProfile(declaration).encounteredError(),
          "invalid checked delimiter");
    delimiter_ptr->m_escape = '\\';
    check(registry.tryConfigureProfile(declaration).hasValue(), "valid checked delimiter");

    using Dependencies = CPhysicalComponentRegistry::CDefinitionDependencies;
    using Result = CResult<std::shared_ptr<const CStreamFieldCodec>>;
    auto dependencies = [](const CTestFieldDefinition& definition) {
        return std::vector<std::string>{definition.m_inner};
    };
    auto factory = [](const CTestFieldDefinition& definition, const Dependencies& available,
                      CCallStackDebugContext&) -> Result {
        return available.tryGet<CStreamFieldCodec>(definition.m_inner);
    };
    check(registry.tryAddDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>({}, factory)
              .encounteredError(),
          "missing checked dependency callback");
    check(
        registry
            .tryAddDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(dependencies, factory)
            .hasValue(),
        "checked factory registered");
    check(
        registry
            .tryAddDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(dependencies, factory)
            .encounteredError(),
        "duplicate checked factory");
    auto custom = std::make_shared<CTestFieldDefinition>();
    custom->m_id = "checked.custom";
    custom->m_inner = "lo6rs.field.quoted.v1";
    declaration.m_definitions = {custom};
    check(registry.tryConfigureProfile(declaration).hasValue(), "valid custom checked factory");
    custom->m_inner = "lo6rs.integer.decimal.v1";
    check(registry.tryConfigureProfile(declaration).encounteredError(), "wrong dependency family");
    custom->m_inner = "lo6rs.field.quoted.v1";
    check(registry.tryConfigureProfile(declaration).hasValue(), "retry checked factory");
}
void recursive_profiles() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    auto integer_ptr = std::make_shared<CPhysicalFixedIntegerDefinition>();
    integer_ptr->m_id = "example.int";
    integer_ptr->m_bytes = 3;
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    auto base64_ptr = std::make_shared<CPhysicalBase64FieldDefinition>();
    base64_ptr->m_id = "example.base64";
    base64_ptr->m_outer = "example.outer";
    auto outer_ptr = std::make_shared<CTestFieldDefinition>();
    outer_ptr->m_id = "example.outer";
    outer_ptr->m_inner = "lo6rs.field.quoted.v1";
    auto framed_ptr = std::make_shared<CPhysicalFramedIntegerDefinition>();
    framed_ptr->m_id = "example.framed";
    framed_ptr->m_integer = integer_ptr->m_id;
    framed_ptr->m_frame = base64_ptr->m_id;
    // A second consumer shares the same Base64 component. All definitions,
    // including those not bound to document slots, must be prepared once.
    auto shared_ptr = std::make_shared<CPhysicalFramedIntegerDefinition>();
    shared_ptr->m_id = "example.shared";
    shared_ptr->m_integer = integer_ptr->m_id;
    shared_ptr->m_frame = base64_ptr->m_id;
    declaration.m_definitions = {framed_ptr, base64_ptr, outer_ptr, integer_ptr, shared_ptr};
    declaration.m_profile.m_bindings = {{"integer", framed_ptr->m_id}};
    rejects([&] { registry.compile(declaration); }); // Host has not allowed this class.
    using Dependencies = CPhysicalComponentRegistry::CDefinitionDependencies;
    unsigned calls = 0;
    auto dependencies = [](const CTestFieldDefinition& definition) {
        return std::vector<std::string>{definition.m_inner};
    };
    auto factory = [&](const CTestFieldDefinition& definition, const Dependencies& available) {
        ++calls;
        return available.get<CStreamFieldCodec>(definition.m_inner);
    };
    registry.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(dependencies, factory);
    rejects([&] {
        registry.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(dependencies,
                                                                               factory);
    });
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto direct = CStreamConfiguration::native(StreamGrammar::TEXT);
    direct.m_values.m_pIntegers = framed_integer(
        fixed_width_integer(3, StreamByteOrder::BIG_ENDIAN_ORDER), base64_field(quoted_field()));
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, a);
    check(calls == 1, "definition was not constructed exactly once");
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "recursive profile differs from direct composition");
    check_graph(prepared, bytes);
    std::reverse(declaration.m_definitions.begin(), declaration.m_definitions.end());
    check(graph_bytes(registry.compile(declaration), a) == bytes, "definition order matters");
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, declaration));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& profile = dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(profile), a) == bytes,
              "recursive bootstrap changed bytes");
    }
    const auto calls_before_cycle = calls;
    outer_ptr->m_inner = base64_ptr->m_id;
    rejects([&] { registry.compile(declaration); }); // Multi-node cycle.
    outer_ptr->m_inner = outer_ptr->m_id;
    rejects([&] { registry.compile(declaration); }); // Self cycle.
    check(calls == calls_before_cycle, "cyclic graph executed a constructor");
    outer_ptr->m_inner = "missing";
    rejects([&] { registry.compile(declaration); });
    outer_ptr->m_inner = integer_ptr->m_id;
    rejects([&] { registry.compile(declaration); }); // Wrong family.
    outer_ptr->m_inner = "lo6rs.field.quoted.v1";
    CContext limits;
    limits.limits().m_maxDepth = 2;
    rejects([&] { registry.compile(declaration, limits); });
    limits = {};
    limits.limits().m_maxString = 16; // Local IDs fit; the named host dependency does not.
    rejects([&] { registry.compile(declaration, limits); });
    CPhysicalComponentRegistry duplicate_edges;
    duplicate_edges.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(
        [](const CTestFieldDefinition& definition) {
            return std::vector<std::string>{definition.m_inner, definition.m_inner};
        },
        factory);
    check(graph_bytes(duplicate_edges.compile(declaration), a) == bytes,
          "repeated dependency changed resolution");
    CPhysicalComponentRegistry undeclared;
    undeclared.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(
        [](const CTestFieldDefinition&) { return std::vector<std::string>{}; }, factory);
    rejects([&] { undeclared.compile(declaration); });
    CPhysicalComponentRegistry null_factory;
    rejects([&] {
        null_factory.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>({}, factory);
    });
    rejects([&] {
        null_factory.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(dependencies,
                                                                                   {});
    });
    null_factory.addDefinitionFactory<CTestFieldDefinition, CStreamFieldCodec>(
        dependencies, [](const CTestFieldDefinition&, const Dependencies&) {
            return std::shared_ptr<const CStreamFieldCodec>{};
        });
    rejects([&] { null_factory.compile(declaration); });
    check(graph_bytes(prepared, a) == bytes, "failed dependency resolution changed prepared plan");
    check(graph_bytes(registry.compile(declaration), a) == bytes, "registry changed after failure");
    rejects([&] { registry.compile(declaration.m_profile); });
}
void reflected_string_profiles() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    auto index_ptr = std::make_shared<CPhysicalFixedIndexDefinition>();
    index_ptr->m_id = "example.index";
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    auto quote_ptr = std::make_shared<CPhysicalDelimitedFieldDefinition>();
    quote_ptr->m_id = "example.quote";
    quote_ptr->m_open = '"';
    quote_ptr->m_close = '"';
    quote_ptr->m_escape = ',';
    quote_ptr->m_mappings = {{'A', 'a'}};
    auto base64_ptr = std::make_shared<CPhysicalBase64FieldDefinition>();
    base64_ptr->m_id = "example.base64";
    base64_ptr->m_outer = quote_ptr->m_id;
    auto framed_ptr = std::make_shared<CPhysicalFramedIndexDefinition>();
    framed_ptr->m_id = "example.framed";
    framed_ptr->m_index = index_ptr->m_id;
    framed_ptr->m_frame = base64_ptr->m_id;
    auto string_ptr = std::make_shared<CPhysicalLengthStringDefinition>();
    string_ptr->m_id = "example.string";
    string_ptr->m_length = framed_ptr->m_id;
    declaration.m_definitions = {string_ptr, framed_ptr, base64_ptr, quote_ptr, index_ptr};
    declaration.m_profile.m_bindings = {{"string", string_ptr->m_id}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    a.m_name = "Hello";
    auto direct = CStreamConfiguration::native(StreamGrammar::WIRE);
    direct.m_values.m_pStrings = length_prefixed_string(framed_index(
        network_index32(), base64_field(delimited_field({'"', '"', ',', {{'A', 'a'}}}))));
    const auto prepared = registry.compile(declaration);
    const auto escaped_bytes = graph_bytes(prepared, a);
    check(escaped_bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected length string differs from direct composition");
    check(escaped_bytes.find("\",a,a,a,aBQ==\"Hello") != std::string::npos,
          "custom reflected escape mapping not applied");
    quote_ptr->m_mappings.clear();
    const auto plain = registry.compile(declaration);
    const auto bytes = graph_bytes(plain, a);
    check(bytes.find("\"AAAABQ==\"Hello") != std::string::npos,
          "reflected Base64 network length missing");
    check(graph_bytes(prepared, a) == escaped_bytes, "editing delimiter changed prepared plan");
    std::istringstream payload(bytes);
    const auto graph = plain.readGraphStrict(payload);
    const auto& root = dynamic_cast<const CPhysicalFixture&>(graph.root());
    check(root.m_name == "Hello" && root.m_values == a.m_values && root.m_pNext &&
              root.m_pNext->m_pNext == &root,
          "reflected string graph round trip failed");
    for (bool escaped : {false, true}) {
        if (escaped)
            quote_ptr->m_mappings = {{'A', 'a'}};
        for (const auto* bootstrap_ptr :
             {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
            std::istringstream input(graph_bytes(*bootstrap_ptr, declaration));
            const auto restored = bootstrap_ptr->readGraphStrict(input);
            const auto& profile =
                dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
            check(graph_bytes(registry.compile(profile), a) == (escaped ? escaped_bytes : bytes),
                  "reflected string bootstrap changed bytes");
        }
    }
    quote_ptr->m_mappings.clear();
    quote_ptr->m_mappings.resize(257);
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_mappings = {{'A', 'a'}};
    quote_ptr->m_mappings.front().replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_mappings.clear();
    quote_ptr->m_open = -2;
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_open = '"';
    quote_ptr->m_close = 256;
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_close = '"';
    quote_ptr->m_escape = '"';
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_escape = ',';
    quote_ptr->m_mappings = {{256, 'a'}};
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_mappings = {{'A', 'a'}, {'B', 'a'}};
    rejects([&] { registry.compile(declaration); });
    quote_ptr->m_mappings.clear();
    index_ptr->m_order = static_cast<StreamByteOrder>(99);
    rejects([&] { registry.compile(declaration); });
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    framed_ptr->m_index = quote_ptr->m_id;
    rejects([&] { registry.compile(declaration); });
    framed_ptr->m_index = index_ptr->m_id;
    string_ptr->m_length = "missing";
    rejects([&] { registry.compile(declaration); });
    string_ptr->m_length = framed_ptr->m_id;
    declaration.m_profile.m_base = "lo6rs.text.v1";
    rejects([&] { registry.compile(declaration); }); // Raw string payload is binary-only.
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    check(graph_bytes(registry.compile(declaration), a) == bytes,
          "failed string definition changed registry");
}
void reflected_unicode_and_framing_profiles() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    auto integer_ptr = std::make_shared<CPhysicalBase128IntegerDefinition>();
    integer_ptr->m_id = "example.integer";
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    auto index_ptr = std::make_shared<CPhysicalBase128IndexDefinition>();
    index_ptr->m_id = "example.index";
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    auto scalar_ptr = std::make_shared<CPhysicalUnicodeScalarIndexDefinition>();
    scalar_ptr->m_id = "example.scalar";
    scalar_ptr->m_encoding = StreamCharacterEncoding::UTF8;
    auto unicode_ptr = std::make_shared<CPhysicalUnicodeStringDefinition>();
    unicode_ptr->m_id = "example.unicode";
    unicode_ptr->m_length = index_ptr->m_id;
    unicode_ptr->m_encoding = StreamCharacterEncoding::UTF16_BE;
    unicode_ptr->m_unit = StreamCharacterLengthUnit::CODE_UNITS;
    auto indent_ptr = std::make_shared<CPhysicalIndentedFieldDefinition>();
    indent_ptr->m_id = "example.indent";
    indent_ptr->m_indent = "\t ";
    auto base64_ptr = std::make_shared<CPhysicalBase64FieldDefinition>();
    base64_ptr->m_id = "example.base64";
    base64_ptr->m_outer = indent_ptr->m_id;
    auto string_ptr = std::make_shared<CPhysicalFramedStringDefinition>();
    string_ptr->m_id = "example.string";
    string_ptr->m_frame = base64_ptr->m_id;
    declaration.m_definitions = {string_ptr, unicode_ptr, base64_ptr, scalar_ptr,
                                 indent_ptr, integer_ptr, index_ptr};
    declaration.m_profile.m_bindings = {{"integer", integer_ptr->m_id},
                                        {"string.value", unicode_ptr->m_id}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    a.m_name = "A\xf0\x9f\x98\x80\n";
    auto direct = CStreamConfiguration::native(StreamGrammar::WIRE);
    direct.m_values.m_pIntegers = base128_integer(StreamByteOrder::BIG_ENDIAN_ORDER);
    direct.m_values.bindString(
        StreamStringRole::VALUE,
        unicode_length_string(base128_index(StreamByteOrder::BIG_ENDIAN_ORDER),
                              StreamCharacterEncoding::UTF16_BE,
                              StreamCharacterLengthUnit::CODE_UNITS));
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, a);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected Unicode profile differs from direct composition");
    auto verify = [&](const CPreparedSerializationPlan& format, const std::string& encoded) {
        std::istringstream in(encoded);
        auto graph = format.readGraphStrict(in);
        const auto& root = dynamic_cast<const CPhysicalFixture&>(graph.root());
        check(root.m_name == a.m_name && root.m_values == a.m_values && root.m_pNext &&
                  root.m_pNext->m_pNext == &root,
              "Unicode/framed profile graph mismatch");
    };
    verify(prepared, bytes);
    unicode_ptr->m_length = scalar_ptr->m_id;
    unicode_ptr->m_unit = StreamCharacterLengthUnit::SCALAR_VALUES;
    const auto scalar = registry.compile(declaration);
    const auto scalar_bytes = graph_bytes(scalar, a);
    check(scalar_bytes != bytes, "Unicode scalar length did not change encoding");
    verify(scalar, scalar_bytes);
    check(graph_bytes(prepared, a) == bytes, "editing Unicode definition changed prepared plan");
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream in(graph_bytes(*bootstrap_ptr, declaration));
        auto graph = bootstrap_ptr->readGraphStrict(in);
        auto& profile = dynamic_cast<const CParameterizedPhysicalProfile&>(graph.root());
        const auto format = registry.compile(profile);
        check(graph_bytes(format, a) == scalar_bytes, "Unicode bootstrap changed encoding");
        verify(format, scalar_bytes);
    }
    unicode_ptr->m_encoding = static_cast<StreamCharacterEncoding>(99);
    rejects([&] { registry.compile(declaration); });
    unicode_ptr->m_encoding = StreamCharacterEncoding::UTF16_BE;
    unicode_ptr->m_unit = static_cast<StreamCharacterLengthUnit>(99);
    rejects([&] { registry.compile(declaration); });
    unicode_ptr->m_unit = StreamCharacterLengthUnit::SCALAR_VALUES;
    unicode_ptr->m_length = integer_ptr->m_id;
    rejects([&] { registry.compile(declaration); });
    unicode_ptr->m_length = scalar_ptr->m_id;
    index_ptr->m_order = static_cast<StreamByteOrder>(99);
    rejects([&] { registry.compile(declaration); });
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    integer_ptr->m_order = static_cast<StreamByteOrder>(99);
    rejects([&] { registry.compile(declaration); });
    integer_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    scalar_ptr->m_encoding = static_cast<StreamCharacterEncoding>(99);
    rejects([&] { registry.compile(declaration); });
    scalar_ptr->m_encoding = StreamCharacterEncoding::UTF8;
    indent_ptr->m_indent = "";
    rejects([&] { registry.compile(declaration); });
    indent_ptr->m_indent = "x";
    rejects([&] { registry.compile(declaration); });
    indent_ptr->m_indent.assign(17, ' ');
    rejects([&] { registry.compile(declaration); });
    indent_ptr->m_indent = "\t ";
    string_ptr->m_frame = "missing";
    rejects([&] { registry.compile(declaration); });
    string_ptr->m_frame = base64_ptr->m_id;
    declaration.m_profile.m_base = "lo6rs.text.v1";
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_bindings = {{"string.value", string_ptr->m_id}};
    auto text = registry.compile(declaration);
    auto text_direct = CStreamConfiguration::native(StreamGrammar::TEXT);
    text_direct.m_values.bindString(StreamStringRole::VALUE,
                                    framed_string(base64_field(indented_field("\t "))));
    const auto text_bytes = graph_bytes(text, a);
    check(text_bytes == graph_bytes(CPreparedSerializationPlan({text_direct}), a),
          "reflected framed Text differs from direct composition");
    verify(text, text_bytes);
    string_ptr->m_frame = indent_ptr->m_id;
    rejects([&] { registry.compile(declaration); }); // Raw bytes are not text-compatible.
    string_ptr->m_frame = base64_ptr->m_id;
    check(graph_bytes(registry.compile(declaration), a) == text_bytes,
          "failed profile preparation changed registry");
}

// A single numerical component can describe distinct structural quantities:
// a dictionary index, a collection cardinality, and a physical byte extent.
void reflected_collection_profiles() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    declaration.m_profile.m_base = "lo6rs.binary.v1";
    declaration.m_profile.m_binaryRevision = 2;
    auto index_ptr = std::make_shared<CPhysicalFixedIndexDefinition>();
    index_ptr->m_id = "example.index";
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    auto field_ptr = std::make_shared<CPhysicalLengthFieldDefinition>();
    field_ptr->m_id = "example.field";
    field_ptr->m_length = index_ptr->m_id;
    auto collection_ptr = std::make_shared<CPhysicalCountedCollectionDefinition>();
    collection_ptr->m_id = "example.collection";
    collection_ptr->m_count = index_ptr->m_id;
    declaration.m_definitions = {collection_ptr, field_ptr, index_ptr};
    declaration.m_profile.m_bindings = {{"field", field_ptr->m_id},
                                        {"collection", collection_ptr->m_id},
                                        {"index", index_ptr->m_id},
                                        {"count", index_ptr->m_id}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto prepared = registry.compile(declaration);
    const auto bytes = graph_bytes(prepared, a);
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 2;
    direct.m_pIndexComponent = network_index32();
    direct.m_pCountComponent = direct.m_pIndexComponent;
    direct.m_pFieldComponent = length_framed_field(direct.m_pIndexComponent);
    direct.m_pCollectionComponent = counted_collection(direct.m_pIndexComponent);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected structural components differ from direct configuration");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, declaration));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& profile = dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
        const auto format = registry.compile(profile);
        check(graph_bytes(format, a) == bytes, "structural bootstrap changed bytes");
        check_graph(format, bytes);
    }
    // The same dependencies may be changed for the next plan, not an existing one.
    index_ptr->m_order = StreamByteOrder::LITTLE_ENDIAN_ORDER;
    const auto changed = registry.compile(declaration);
    const auto changed_bytes = graph_bytes(changed, a);
    check(changed_bytes != bytes, "editing structural index did not change encoding");
    check_graph(changed, changed_bytes);
    check(graph_bytes(prepared, a) == bytes, "editing index changed existing plan");
    index_ptr->m_order = StreamByteOrder::BIG_ENDIAN_ORDER;
    field_ptr->m_length = "missing";
    rejects([&] { registry.compile(declaration); });
    field_ptr->m_length = collection_ptr->m_id;
    rejects([&] { registry.compile(declaration); });
    field_ptr->m_length = index_ptr->m_id;
    collection_ptr->m_count = "missing";
    rejects([&] { registry.compile(declaration); });
    collection_ptr->m_count = field_ptr->m_id;
    rejects([&] { registry.compile(declaration); });
    collection_ptr->m_count = index_ptr->m_id;
    declaration.m_profile.m_binaryRevision = 1;
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_binaryRevision = 2;
    check(graph_bytes(registry.compile(declaration), a) == bytes,
          "failed structural preparation changed registry");
}
void reflected_dictionary_encodings() {
    CPhysicalComponentRegistry registry;
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_bindings = {{"dictionary.string.entry", "lo6rs.string.base64-quoted.v1"},
                          {"dictionary.string.count", "lo6rs.index.decimal.v1"}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto prepared = registry.compile(profile);
    const auto bytes = graph_bytes(prepared, a);
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 2;
    direct.m_pStringEntryComponent = framed_string(base64_field(quoted_field()));
    direct.m_pStringCountComponent = decimal_index();
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected dictionary encoding differs from direct configuration");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& loaded = dynamic_cast<const CPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(loaded), a) == bytes,
              "dictionary encoding bootstrap changed bytes");
    }
    profile.m_bindings[0].m_component = "lo6rs.string.dictionary.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings[0].m_component = "lo6rs.index.decimal.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings[0].m_component = "lo6rs.string.base64-quoted.v1";
    profile.m_bindings.pop_back();
    rejects([&] { registry.compile(profile); });
    check(graph_bytes(prepared, a) == bytes, "failed preparation changed existing dictionary plan");
}
void reflected_class_dictionary_encoding() {
    CPhysicalComponentRegistry registry;
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_bindings = {{"dictionary.string.entry", "lo6rs.string.base64-quoted.v1"},
                          {"dictionary.string.count", "lo6rs.index.decimal.v1"},
                          {"dictionary.class.string", "lo6rs.string.quoted.v1"},
                          {"dictionary.class.index", "lo6rs.index.decimal.v1"},
                          {"schema.digest.dictionary", "lo6rs.crc32-iso-hdlc.v1"}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto prepared = registry.compile(profile);
    const auto bytes = graph_bytes(prepared, a);
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 2;
    direct.m_pStringEntryComponent = framed_string(base64_field(quoted_field()));
    direct.m_pStringCountComponent = decimal_index();
    direct.m_pClassStringComponent = quoted_string();
    direct.m_pClassIndexComponent = decimal_index();
    direct.m_pClassDictionaryDigest = crc32_digest();
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "reflected independent class encoding differs");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& loaded = dynamic_cast<const CPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(loaded), a) == bytes,
              "independent class encoding bootstrap changed bytes");
    }
    const auto plan = prepared.readerKnowledge();
    check(plan && plan->analyze({}).complete(), "independent metadata needs external knowledge");
    profile.m_bindings[2].m_component = "lo6rs.string.dictionary.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings[2].m_component = "lo6rs.index.decimal.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings[2].m_component = "lo6rs.string.quoted.v1";
    profile.m_bindings.erase(profile.m_bindings.begin() + 3);
    rejects([&] { registry.compile(profile); });
    check_graph(prepared, bytes);
}
void reflected_external_dictionaries() {
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    std::istringstream input(graph_bytes(default_stream_binary(), a));
    const auto info = CCompiledBinaryFormat(CBinaryConfiguration::dictionary()).inspect(input);
    CPhysicalComponentRegistry registry;
    int string_calls = 0, class_calls = 0;
    auto strings = info.m_strings;
    auto classes = info.m_classes;
    registry.addComponent<CExternalStringDictionaryProvider>(
        "example.strings.v1",
        std::make_shared<const CExternalStringDictionaryProvider>([&](const CContext&) {
            ++string_calls;
            return std::optional{strings};
        }));
    registry.addComponent<CExternalClassDictionaryProvider>(
        "example.classes.v1",
        std::make_shared<const CExternalClassDictionaryProvider>([&](const CContext&) {
            ++class_calls;
            return std::optional{classes};
        }));
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 2;
    profile.m_bindings = {{"dictionary.string.source", "example.strings.v1"},
                          {"dictionary.string.digest", "lo6rs.crc32-iso-hdlc.v1"},
                          {"dictionary.class.source", "example.classes.v1"},
                          {"schema.digest.dictionary", "lo6rs.crc32-iso-hdlc.v1"}};
    const auto prepared = registry.compile(profile);
    check(string_calls == 0 && class_calls == 0, "preparation invoked provider");
    const auto bytes = graph_bytes(prepared, a);
    check(string_calls == 1 && class_calls == 1, "provider not sampled once on write");
    check_graph(prepared, bytes);
    check(string_calls == 2 && class_calls == 2, "provider not sampled once on read");
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 2;
    direct.m_externalStrings = [strings](const CContext&) { return std::optional{strings}; };
    direct.m_externalClasses = [classes](const CContext&) { return std::optional{classes}; };
    direct.m_pStringDictionaryDigest = crc32_digest();
    direct.m_pClassDictionaryDigest = crc32_digest();
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct}), a),
          "provider binding differs");
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream encoded(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(encoded);
        const auto& loaded = dynamic_cast<const CPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(loaded), a) == bytes,
              "provider bootstrap changed bytes");
        rejects([&] { CPhysicalComponentRegistry{}.compile(loaded); });
    }
    std::reverse(strings.begin(), strings.end());
    rejects([&] { check_graph(prepared, bytes); });
    strings = info.m_strings;
    profile.m_bindings[0].m_component = "example.classes.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings[0].m_component = "example.strings.v1";
    profile.m_bindings.pop_back();
    rejects([&] { registry.compile(profile); });
    check_graph(prepared, bytes);
    rejects([&] {
        registry.addComponent<CExternalStringDictionaryProvider>(
            "example.empty.v1", std::make_shared<const CExternalStringDictionaryProvider>());
        auto invalid = profile;
        invalid.m_bindings = {{"dictionary.string.source", "example.empty.v1"},
                              {"dictionary.string.digest", "lo6rs.crc32-iso-hdlc.v1"}};
        registry.compile(invalid);
    });
}
void reflected_indexed_resource_section() {
    CPhysicalComponentRegistry registry;
    std::optional<ResourceMapping> mapping = ResourceMapping{std::nullopt, "Steel", "Wood"};
    unsigned calls = 0;
    registry.addComponent<ResourceMappingProvider>(
        "example.mapping.source",
        std::make_shared<const ResourceMappingProvider>([&](const CContext&) {
            ++calls;
            return mapping;
        }));
    CParameterizedPhysicalProfile profile;
    profile.m_profile.m_base = "lo6rs.binary.v1";
    profile.m_profile.m_binaryRevision = 4;
    auto section_ptr = std::make_shared<CPhysicalIndexedResourceDefinition>();
    section_ptr->m_id = "example.mapping.section";
    section_ptr->m_name = "textures.mapping";
    section_ptr->m_catalog = "textures";
    section_ptr->m_digest = "lo6rs.crc32-iso-hdlc.v1";
    section_ptr->m_source = "example.mapping.source";
    profile.m_definitions = {section_ptr};
    profile.m_profile.m_extraSections = {section_ptr->m_id};
    const auto prepared = registry.compile(profile);
    const CKnowledgeFact fact{{KnowledgeKind::RESOURCE_MAPPING, "textures"},
                              KnowledgeFidelity::EXACT};
    check(!prepared.readerKnowledge()->analyze({}).complete() &&
              prepared.readerKnowledge()->analyze({fact}).complete(),
          "resource knowledge not propagated");
    check(calls == 0, "resource source invoked during preparation");
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto bytes = graph_bytes(prepared, a);
    check(calls == 1, "resource source not sampled once on write");
    check_graph(prepared, bytes);
    check(calls == 2, "resource source not sampled once on read");
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 4;
    direct.m_extraSections = {indexed_resource_mapping_section(
        "textures.mapping", "textures", crc32_digest(), [&](const CContext&) { return mapping; })};
    check(graph_bytes(CPreparedSerializationPlan({direct}), a) == bytes,
          "resource section differs");
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream encoded(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(encoded);
        const auto& loaded = dynamic_cast<const CParameterizedPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(loaded), a) == bytes,
              "resource profile bootstrap changed bytes");
        rejects([&] { CPhysicalComponentRegistry{}.compile(loaded); });
    }
    std::swap(mapping->at(1), mapping->at(2));
    rejects([&] { check_graph(prepared, bytes); });
    std::swap(mapping->at(1), mapping->at(2));
    section_ptr->m_source = "lo6rs.index.fixed32.v1";
    rejects([&] { registry.compile(profile); });
    section_ptr->m_source = "example.mapping.source";
    section_ptr->m_digest = "lo6rs.index.fixed32.v1";
    rejects([&] { registry.compile(profile); });
    section_ptr->m_digest = "lo6rs.crc32-iso-hdlc.v1";
    profile.m_profile.m_binaryRevision = 3;
    rejects([&] { registry.compile(profile); });
    profile.m_profile.m_binaryRevision = 4;
    section_ptr->m_name = "objects";
    rejects([&] { registry.compile(profile); });
    section_ptr->m_name = "changed.mapping";
    check(graph_bytes(prepared, a) == bytes, "declaration edit changed prepared section");
    registry.addComponent<ResourceMappingProvider>(
        "example.empty.source", std::make_shared<const ResourceMappingProvider>());
    section_ptr->m_source = "example.empty.source";
    rejects([&] { registry.compile(profile); });
}
void reflected_dynamic_vocabulary_digest() {
    CPhysicalComponentRegistry registry;
    CPhysicalProfile profile;
    profile.m_base = "lo6rs.binary.v1";
    profile.m_binaryRevision = 3;
    profile.m_bindings = {{"schema.digest.dynamic", "lo6rs.crc32-iso-hdlc.v1"}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    const auto prepared = registry.compile(profile);
    const auto bytes = graph_bytes(prepared, a);
    auto direct = CBinaryConfiguration::dictionary();
    direct.m_revision = 3;
    direct.m_pDynamicVocabularyDigest = crc32_digest();
    const CCompiledBinaryFormat binary(direct);
    std::ostringstream expected;
    binary.writeGraph(expected, a);
    check(bytes == expected.str(), "reflected vocabulary digest differs");
    std::istringstream inspected(bytes);
    const auto info = binary.inspect(inspected);
    check(info.m_dynamicVocabularyEvidence && !info.m_classDictionaryEvidence,
          "independent vocabulary verification scope lost");
    check_graph(prepared, bytes);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream input(graph_bytes(*bootstrap_ptr, profile));
        const auto restored = bootstrap_ptr->readGraphStrict(input);
        const auto& loaded = dynamic_cast<const CPhysicalProfile&>(restored.root());
        check(graph_bytes(registry.compile(loaded), a) == bytes,
              "vocabulary bootstrap changed bytes");
    }
    profile.m_binaryRevision = 2;
    rejects([&] { registry.compile(profile); });
    profile.m_binaryRevision = 3;
    profile.m_bindings.front().m_component = "lo6rs.index.decimal.v1";
    rejects([&] { registry.compile(profile); });
    profile.m_bindings.front().m_component = "lo6rs.crc32-iso-hdlc.v1";
    profile.m_base = "lo6rs.external.v1";
    rejects([&] { registry.compile(profile); });
    check_graph(prepared, bytes);
}
void reflected_structural_policies() {
    CPhysicalComponentRegistry registry;
    CParameterizedPhysicalProfile declaration;
    auto syntax_ptr = std::make_shared<CPhysicalTextSyntaxDefinition>();
    syntax_ptr->m_id = "example.syntax";
    syntax_ptr->m_bSwapEnclosures = true;
    syntax_ptr->m_bColonAssignment = true;
    syntax_ptr->m_bCommaSeparator = true;
    syntax_ptr->m_indentation = "\t";
    declaration.m_definitions = {syntax_ptr};
    declaration.m_profile.m_bindings = {{"text.syntax", syntax_ptr->m_id}};
    CPhysicalFixture a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto direct_text = CStreamConfiguration::native(StreamGrammar::TEXT);
    direct_text.m_textSyntax = CTextSyntax{'[', ']', '{', '}', ':', ',', "\t"};
    const auto text = registry.compile(declaration);
    const auto text_bytes = graph_bytes(text, a);
    check(text_bytes == graph_bytes(CPreparedSerializationPlan({direct_text}), a),
          "reflected Text syntax differs from direct configuration");
    check_graph(text, text_bytes);
    syntax_ptr->m_indentation = "x";
    rejects([&] { registry.compile(declaration); });
    syntax_ptr->m_indentation = "  ";
    check(graph_bytes(registry.compile(declaration), a) != text_bytes,
          "editing Text syntax did not affect next plan");
    check(graph_bytes(text, a) == text_bytes, "editing syntax affected prepared plan");
    declaration.m_profile.m_base = "lo6rs.wire.v1";
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_base = "lo6rs.text.v1";
    const auto edited_text = graph_bytes(registry.compile(declaration), a);
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream in(graph_bytes(*bootstrap_ptr, declaration));
        auto graph = bootstrap_ptr->readGraphStrict(in);
        const auto& restored = dynamic_cast<const CParameterizedPhysicalProfile&>(graph.root());
        check(graph_bytes(registry.compile(restored), a) == edited_text,
              "Text syntax bootstrap changed bytes");
    }
    auto layout_ptr = std::make_shared<CPhysicalBinaryLayoutDefinition>();
    layout_ptr->m_id = "example.layout";
    layout_ptr->m_magic = "TEST";
    layout_ptr->m_sections = {BinarySection::OBJECTS};
    layout_ptr->m_strings = StringRepresentation::TERMINATED;
    layout_ptr->m_schemas = BinarySchemaSource::EXTERNAL;
    layout_ptr->m_evolution = BinarySchemaEvolution::EXACT;
    layout_ptr->m_framing = BinaryFieldFraming::POSITIONAL;
    layout_ptr->m_references = BinaryReferenceEncoding::LEGACY_STRING;
    declaration.m_definitions = {layout_ptr};
    declaration.m_profile.m_base = "lo6rs.binary.v1";
    declaration.m_profile.m_binaryRevision = 2;
    declaration.m_profile.m_bindings = {{"integer", "lo6rs.integer.zigzag.v1"},
                                        {"binary.layout", layout_ptr->m_id}};
    auto direct_binary = CBinaryConfiguration::packed();
    direct_binary.m_magic = "TEST";
    direct_binary.m_revision = 2;
    direct_binary.m_strings = StringRepresentation::TERMINATED;
    // The selected base retains its original index/count widths unless overridden.
    direct_binary.m_indices = BinaryIndexEncoding::VARUINT;
    direct_binary.m_collectionCounts = BinaryIndexEncoding::VARUINT;
    auto values = binary_detail::value_configuration(direct_binary);
    values.m_roles.fill(nullptr);
    values.m_pIntegers = zigzag_integer();
    direct_binary.m_valueComponents = values;
    const auto binary = registry.compile(declaration);
    const auto bytes = graph_bytes(binary, a);
    check(bytes == graph_bytes(CPreparedSerializationPlan({direct_binary}), a),
          "reflected Binary layout differs from direct configuration");
    check_graph(binary, bytes);
    std::reverse(declaration.m_profile.m_bindings.begin(), declaration.m_profile.m_bindings.end());
    check(graph_bytes(registry.compile(declaration), a) == bytes,
          "layout binding depends on declaration order");
    for (const auto* bootstrap_ptr :
         {&default_stream_text(), &default_stream_binary(), &default_stream_wire()}) {
        std::istringstream in(graph_bytes(*bootstrap_ptr, declaration));
        auto graph = bootstrap_ptr->readGraphStrict(in);
        const auto& restored = dynamic_cast<const CParameterizedPhysicalProfile&>(graph.root());
        check(graph_bytes(registry.compile(restored), a) == bytes,
              "Binary layout bootstrap changed bytes");
    }
    layout_ptr->m_evolution = BinarySchemaEvolution::COMPATIBLE;
    rejects([&] { registry.compile(declaration); });
    layout_ptr->m_evolution = BinarySchemaEvolution::EXACT;
    layout_ptr->m_sections.push_back(BinarySection::OBJECTS);
    rejects([&] { registry.compile(declaration); });
    layout_ptr->m_sections.pop_back();
    layout_ptr->m_magic = "bad";
    rejects([&] { registry.compile(declaration); });
    layout_ptr->m_magic = "TEST";
    declaration.m_profile.m_binaryRevision = 1;
    rejects([&] { registry.compile(declaration); });
    declaration.m_profile.m_binaryRevision = 2;
    layout_ptr->m_schemas = BinarySchemaSource::VERSIONED_EXTERNAL;
    rejects([&] { registry.compile(declaration); });
    layout_ptr->m_classVersions = {{"CPhysicalFixture", 7}};
    const auto versioned = registry.compile(declaration);
    const auto versioned_bytes = graph_bytes(versioned, a);
    check(versioned_bytes != bytes, "versioned policy did not change encoding");
    check_graph(versioned, versioned_bytes);
    layout_ptr->m_classVersions.push_back({"CPhysicalFixture", 8});
    rejects([&] { registry.compile(declaration); });
    layout_ptr->m_classVersions.pop_back();
    layout_ptr->m_classVersions.front().m_version = 8;
    std::istringstream wrong(versioned_bytes);
    rejects([&] { registry.compile(declaration).readGraphStrict(wrong); });
    check_graph(versioned, versioned_bytes);
    check(graph_bytes(binary, a) == bytes, "layout edit affected original plan");
    declaration.m_profile.m_base = "lo6rs.text.v1";
    rejects([&] { registry.compile(declaration); });
}

void invalid() {
    CPhysicalComponentRegistry registry;
    rejects([&] {
        registry.addComponent<CStreamStringCodec>("lo6rs.string.quoted.v1", quoted_string());
    });
    rejects([&] { registry.addComponent<CStreamStringCodec>("", quoted_string()); });
    rejects([&] { registry.addComponent<CStreamStringCodec>("custom.null.v1", {}); });
    registry.addComponent<CStreamStringCodec>("custom.string.v1", quoted_string());
    rejects(
        [&] { registry.addComponent<CStreamIntegerCodec>("custom.string.v1", decimal_integer()); });
    CPhysicalProfile profile;
    profile.m_version = 2;
    rejects([&] { registry.compile(profile); });
    profile.m_version = 1;
    profile.m_base = "missing";
    rejects([&] { registry.compile(profile); });
    profile.m_base = "lo6rs.text.v1";
    profile.m_bindings = {{"string", "missing"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings = {{"string", "lo6rs.integer.decimal.v1"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings = {{"bogus", "lo6rs.string.quoted.v1"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings = {{"string", "lo6rs.string.quoted.v1"},
                          {"string", "lo6rs.string.quoted.v1"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings = {{"string.class", "lo6rs.string.quoted.v1"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings = {{"index", "lo6rs.index.fixed32.v1"}};
    rejects([&] { registry.compile(profile); });
    profile.m_bindings.clear();
    profile.m_binaryRevision = 2;
    rejects([&] { registry.compile(profile); });
    profile.m_binaryRevision = 0;
    profile.m_sectionOrder = {"objects"};
    rejects([&] { registry.compile(profile); });
    profile = customized();
    registry.addComponent<CStreamCollectionCodec>("example.marked.v1",
                                                  marked_collection('B', 'I', 'E'));
    profile.m_binaryRevision = 1;
    rejects([&] { registry.compile(profile); });
    profile.m_binaryRevision = 2;
    profile.m_sectionOrder = {"objects", "strings", "strings"};
    rejects([&] { registry.compile(profile); });
    profile = customized();
    CContext limited;
    limited.limits().m_maxCollection = 1;
    rejects([&] { registry.compile(profile, limited); });
    limited = {};
    limited.limits().m_maxString = 2;
    rejects([&] { registry.compile(profile, limited); });
    profile.replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { registry.compile(profile); });
    profile.replaceGenericData(nullptr);
    profile.m_bindings.front().replaceGenericData(std::make_unique<CGenericData>());
    rejects([&] { registry.compile(profile); });
    profile.m_bindings.front().replaceGenericData(nullptr);
    // Failed compilation must not change the registry or its existing profiles.
    (void)registry.compile(profile);
}
} // namespace
int main() try {
    declaration_contracts();
    defaults();
    reflected_self_describing_binary();
    reader_knowledge();
    reflected_digest_profiles();
    transport();
    sections();
    stream_overrides();
    floating_profiles();
    checked_component_factories();
    boolean_profiles();
    base64_profiles();
    invalid();
    parameterized_profiles();
    recursive_profiles();
    reflected_string_profiles();
    reflected_collection_profiles();
    reflected_unicode_and_framing_profiles();
    reflected_structural_policies();
    reflected_dictionary_encodings();
    reflected_external_dictionaries();
    reflected_class_dictionary_encoding();
    reflected_dynamic_vocabulary_digest();
    reflected_indexed_resource_section();
    std::cout << "physical profiles PASS\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
