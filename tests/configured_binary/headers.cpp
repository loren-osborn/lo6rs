#include "fixture.hpp"

class CNetworkHeader final : public CStreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t extra) const override {
        return 20 + 4 * (3 + extra);
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream& out, const CStreamBinaryHeader& h) const override {
        auto index_ptr = network_index32();
        out.write(h.m_magic.data(), static_cast<std::streamsize>(h.m_magic.size()));
        index_ptr->write(out, h.m_total);
        index_ptr->write(out, h.m_flags);
        index_ptr->write(out, h.m_revision);
        index_ptr->write(out, h.m_offsets.size());
        for (auto i : h.m_offsets)
            index_ptr->write(out, i);
    }
    CStreamBinaryHeader read(std::istream& in, std::size_t extra) const override {
        auto index_ptr = network_index32();
        CStreamBinaryHeader h;
        h.m_magic.resize(4);
        if (!in.read(h.m_magic.data(), 4))
            throw CLegacyException("truncated header magic");
        h.m_total = index_ptr->read(in);
        h.m_flags = static_cast<std::uint32_t>(index_ptr->read(in));
        h.m_revision = static_cast<std::uint32_t>(index_ptr->read(in));
        if (index_ptr->read(in) != 3 + extra)
            throw CLegacyException("header count mismatch");
        for (std::size_t i = 0; i < 3 + extra; ++i)
            h.m_offsets.push_back(index_ptr->read(in));
        return h;
    }
};
class CShortHeader final : public CStreamBinaryHeaderCodec {
public:
    std::size_t extent(std::size_t) const override {
        return 8;
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    void write(std::ostream&, const CStreamBinaryHeader&) const override {}
    CStreamBinaryHeader read(std::istream&, std::size_t) const override {
        return {};
    }
};
void independent_header() {
    auto cfg = CBinaryConfiguration::dictionary();
    cfg.m_magic = "TEST";
    cfg.m_revision = 2;
    cfg.m_pHeaderComponent = std::make_shared<CNetworkHeader>();
    cfg.m_sections = {BinarySection::OBJECTS, BinarySection::STRINGS, BinarySection::CLASSES};
    CCompiledBinaryFormat custom(cfg);
    CEntry a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto bytes = graph_bytes(custom, a);
    LO6RS_TEST_CHECK(bytes.substr(0, 4) == "TEST");
    auto info = inspect(custom, bytes);
    LO6RS_TEST_CHECK(info.m_sectionOffsets[2] == 32 && info.m_size == bytes.size());
    auto g = load_graph(custom, bytes);
    check_graph(g, a, b);
    for (std::size_t i = 0; i < bytes.size(); ++i)
        LO6RS_TEST_THROWS(load_graph(custom, bytes.substr(0, i)));
    auto bad = bytes;
    bad[19] = 2;
    LO6RS_TEST_THROWS(load_graph(custom, bad));
    bad = bytes;
    bad[31] = 0;
    LO6RS_TEST_THROWS(load_graph(custom, bad));
    std::istringstream concatenated(bytes + bytes);
    auto first = custom.readGraphStrict(concatenated);
    auto second = custom.readGraphStrict(concatenated);
    check_graph(first, a, b);
    check_graph(second, a, b);
    cfg.m_revision = 1;
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(cfg));
    cfg.m_revision = 2;
    cfg.m_pHeaderComponent = std::make_shared<CShortHeader>();
    CCompiledBinaryFormat broken(cfg);
    std::ostringstream out;
    LO6RS_TEST_THROWS(broken.writeGraph(out, a));
    LO6RS_TEST_CHECK(out.str().empty());
    LO6RS_TEST_THROWS(load_graph(broken, bytes));
    auto bare = CBinaryConfiguration::packed();
    bare.m_pHeaderComponent = std::make_shared<CNetworkHeader>();
    LO6RS_TEST_THROWS(CCompiledBinaryFormat(bare));
}
