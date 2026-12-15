#include "fixture.hpp"

// Independently implemented dictionary section and a codec referencing it.
class CExtraDictionaryState final : public CStreamSectionState {
    CStreamDictionary<std::string> m_ids;
    memory::Vector<std::string> m_entries;

public:
    std::size_t intern(std::string_view value, const CContext& c) {
        if (auto id = m_ids.find(std::string(value)))
            return *id;
        auto id = m_ids.append(std::string(value), c.limits().m_maxCollection);
        m_entries.emplace_back(value);
        return id;
    }
    const std::string& lookup(std::size_t id) const {
        if (id >= m_entries.size())
            throw CLegacyException("invalid extra dictionary index");
        return m_entries[id];
    }
    void write(std::ostream& out, const CContext& c, const CStreamStringServices&) override {
        auto count_ptr = network_index32();
        auto codec_ptr = length_prefixed_string(count_ptr);
        count_ptr->write(out, m_entries.size());
        for (const auto& entry : m_entries)
            codec_ptr->write(out, entry, c, {});
    }
    void read(std::istream& in, const CContext& c, const CStreamStringServices&) override {
        auto count_ptr = network_index32();
        auto codec_ptr = length_prefixed_string(count_ptr);
        auto n = count_ptr->read(in);
        if (n > c.limits().m_maxCollection)
            throw CLegacyException("extra dictionary limit");
        for (std::size_t i = 0; i < n; ++i) {
            auto value = codec_ptr->read(in, c, {});
            if (m_ids.find(value))
                throw CLegacyException("duplicate extra dictionary value");
            (void)intern(value, c);
        }
    }
};
class CExtraDictionary final : public CStreamSectionComponent {
    std::string m_name;
    memory::Vector<std::string> m_dependencies;

public:
    explicit CExtraDictionary(std::string name = "extra", memory::Vector<std::string> deps = {})
        : m_name(std::move(name)), m_dependencies(std::move(deps)) {}
    CStreamSectionSpec specification() const override {
        return {m_name, m_dependencies};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const override {
        return std::make_unique<CExtraDictionaryState>();
    }
};
class CExtraDictionaryCodec final : public stream_detail::CLegacyStringCodec {
    static CExtraDictionaryState& state(const CStreamStringServices& s) {
        auto* result_ptr = dynamic_cast<CExtraDictionaryState*>(&s.section("extra"));
        if (!result_ptr)
            throw CLegacyException("wrong extra dictionary state type");
        return *result_ptr;
    }

public:
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    memory::Vector<std::string> sectionDependencies() const override {
        return {"extra"};
    }
    void write(std::ostream& out, std::string_view value, const CContext& c,
               const CStreamStringServices& s) const override {
        network_index32()->write(out, state(s).intern(value, c));
    }
    std::string read(std::istream& in, const CContext&,
                     const CStreamStringServices& s) const override {
        return state(s).lookup(network_index32()->read(in));
    }
};
void external_sections() {
    CRecord a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto config = CBinaryConfiguration::dictionary();
    config.m_revision = 2;
    auto values = CStreamValueConfiguration::packed();
    values.m_pStrings = std::make_shared<CExtraDictionaryCodec>();
    values.m_roles[static_cast<std::size_t>(StreamStringRole::CLASS_NAME)] = dictionary_string();
    values.m_roles[static_cast<std::size_t>(StreamStringRole::SCHEMA)] = dictionary_string();
    config.m_valueComponents = values;
    config.m_pIndexComponent = network_index32();
    config.m_pCountComponent = network_index32();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(config));
    config.m_extraSections.push_back(std::make_shared<CExtraDictionary>());
    config.m_sectionOrder = {"objects", "extra", "classes", "strings"};
    config.m_pFieldComponent = length_framed_field(network_index32());
    CCompiledBinaryFormat format(config);
    std::stringstream out;
    format.writeGraph(out, a);
    auto bytes = out.str();
    auto graph = format.readGraphStrict(out);
    check(dynamic_cast<CRecord&>(graph.root()));
    std::istringstream metadata(bytes);
    auto info = format.inspect(metadata);
    LO6RS_TEST_CHECK(info.m_sectionOffsets[2] < info.m_extraSectionOffsets.at("extra"));
    LO6RS_TEST_CHECK(info.m_extraSectionOffsets.at("extra") < info.m_sectionOffsets[1]);
    std::stringstream again;
    format.writeGraph(again, a);
    LO6RS_TEST_CHECK(bytes == again.str()); // no stale dictionary state
    for (std::size_t n = 0; n < bytes.size(); ++n) {
        std::istringstream truncated(bytes.substr(0, n));
        LO6RS_TEST_THROWS(format.readGraphStrict(truncated));
    }
    auto corrupt = bytes;
    // First custom section offset is at byte 48. Make it point into the header.
    for (std::size_t i = 48; i < 56; ++i)
        corrupt[i] = 0;
    std::istringstream invalid_offset(corrupt);
    LO6RS_TEST_THROWS(format.readGraphStrict(invalid_offset));
    // A dictionary cannot depend on the very objects that require it.
    config.m_extraSections[0] =
        std::make_shared<CExtraDictionary>("extra", memory::Vector<std::string>{"objects"});
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(config));
    config.m_extraSections[0] = std::make_shared<CExtraDictionary>("strings");
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(config));
}
