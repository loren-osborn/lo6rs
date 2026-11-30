#include "fixture.hpp"

class EmptySectionState final : public StreamSectionState {
public:
    void write(std::ostream&, const Context&, const StreamStringServices&) override {}
    void read(std::istream&, const Context&, const StreamStringServices&) override {}
};
class EmptySection final : public StreamSectionComponent {
public:
    StreamSectionSpec specification() const override {
        return {"empty", {}};
    }
    StreamRepresentation representation() const noexcept override {
        return StreamRepresentation::binary_only;
    }
    std::unique_ptr<StreamSectionState> create(StreamDirection, const Context&) const override {
        return std::make_unique<EmptySectionState>();
    }
};
void empty_auxiliary_sections() {
    Record a, b;
    a.next = &b;
    b.next = &a;
    auto config = BinaryConfiguration::dictionary();
    config.revision = 2;
    config.extra_sections.push_back(std::make_shared<EmptySection>());
    for (const auto& order :
         {memory::Vector<std::string>{"empty", "objects", "strings", "classes"},
          memory::Vector<std::string>{"strings", "empty", "classes", "objects"},
          memory::Vector<std::string>{"objects", "strings", "classes", "empty"}}) {
        config.section_order = order;
        CompiledBinaryFormat f(config);
        std::stringstream out;
        f.write_graph(out, a);
        auto graph = f.read_graph_strict(out);
        check(dynamic_cast<Record&>(graph.root()));
        std::istringstream metadata(out.str());
        CHECK(f.inspect(metadata).extra_section_offsets.contains("empty"));
    }
}
