#include "fixture.hpp"

class CEmptySectionState final : public CStreamSectionState {
public:
    void write(std::ostream&, const CContext&, const CStreamStringServices&) override {}
    void read(std::istream&, const CContext&, const CStreamStringServices&) override {}
};
class CEmptySection final : public CStreamSectionComponent {
public:
    CStreamSectionSpec specification() const override {
        return {"empty", {}};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const override {
        return std::make_unique<CEmptySectionState>();
    }
};
void empty_auxiliary_sections() {
    CRecord a, b;
    a.m_pNext = &b;
    b.m_pNext = &a;
    auto config = CBinaryConfiguration::dictionary();
    config.m_revision = 2;
    config.m_extraSections.push_back(std::make_shared<CEmptySection>());
    for (const auto& order :
         {memory::Vector<std::string>{"empty", "objects", "strings", "classes"},
          memory::Vector<std::string>{"strings", "empty", "classes", "objects"},
          memory::Vector<std::string>{"objects", "strings", "classes", "empty"}}) {
        config.m_sectionOrder = order;
        CCompiledBinaryFormat f(config);
        std::stringstream out;
        f.writeGraph(out, a);
        auto graph = f.readGraphStrict(out);
        check(dynamic_cast<CRecord&>(graph.root()));
        std::istringstream metadata(out.str());
        LO6RS_TEST_CHECK(f.inspect(metadata).m_extraSectionOffsets.contains("empty"));
        auto staged = f.encodeGraphSections(a);
        LO6RS_TEST_CHECK(staged.m_sections.contains("empty") &&
                         staged.m_sections.at("empty").empty());
        LO6RS_TEST_CHECK(f.joinSections(staged) == out.str());
        auto independent_graph = f.readGraphSections(staged);
        check(dynamic_cast<CRecord&>(independent_graph.root()));
    }
}
