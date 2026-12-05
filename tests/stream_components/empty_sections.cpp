#include "fixture.hpp"

class EmptySectionState final : public CStreamSectionState {
public:
    void write(std::ostream&, const CContext&, const CStreamStringServices&) override {}
    void read(std::istream&, const CContext&, const CStreamStringServices&) override {}
};
class EmptySection final : public CStreamSectionComponent {
public:
    CStreamSectionSpec specification() const override {
        return {"empty", {}};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::BINARY_ONLY;
    }
    std::unique_ptr<CStreamSectionState> create(StreamDirection, const CContext&) const override {
        return std::make_unique<EmptySectionState>();
    }
};
void empty_auxiliary_sections() {
    CRecord a, b;
    a.next = &b;
    b.next = &a;
    auto config = CBinaryConfiguration::dictionary();
    config.m_revision = 2;
    config.m_extraSections.push_back(std::make_shared<EmptySection>());
    for (const auto& order :
         {memory::Vector<std::string>{"empty", "objects", "strings", "classes"},
          memory::Vector<std::string>{"strings", "empty", "classes", "objects"},
          memory::Vector<std::string>{"objects", "strings", "classes", "empty"}}) {
        config.m_sectionOrder = order;
        CCompiledBinaryFormat f(config);
        std::stringstream out;
        f.write_graph(out, a);
        auto graph = f.read_graph_strict(out);
        check(dynamic_cast<CRecord&>(graph.root()));
        std::istringstream metadata(out.str());
        CHECK(f.inspect(metadata).m_extraSectionOffsets.contains("empty"));
    }
}
