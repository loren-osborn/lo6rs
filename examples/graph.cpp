// Build and run lo6rs_graph_demo. Add --inspect for the stream metadata editor.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
namespace demo {
struct CTestNode : CObject {
    std::string m_label;
    std::vector<CTestNode*> m_neighbours;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CWeightedNode : CTestNode {
    int m_weight = 1;
    LO6RS_DECLARE_CLASS(CWeightedNode, CTestNode);
};
} // namespace demo
LO6RS_BEGIN_CLASS_NAMED(demo::CTestNode, "demo::Node", "Graph Node")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROPERTY_NAMED(m_neighbours, "neighbours", "Neighbours",
                     sequence_type<demo::CTestNode*>(object_pointer_type<demo::CTestNode>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(demo::CWeightedNode, "demo::WeightedNode", "Weighted Node")
LO6RS_PROPERTY_NAMED(m_weight, "weight", "Weight", integer_type<int>(1, 100));
LO6RS_PROFILE_NAMED("old", "Historical Node", "old::Vertex", "Vertex", {{"weight", "Cost"}});
LO6RS_END_CLASS()
int main(int argc, char** argv_ptr) {
    try {
        demo::CTestNode a;
        demo::CWeightedNode b;
        a.m_label = "Start";
        b.m_label = "Target";
        b.m_weight = 7;
        a.m_neighbours = {&b, &b};
        b.m_neighbours = {&a};
        serialization::CSerializationOptions context;
        // Limit factory use when loading externally supplied data. Only these two
        // classes are valid for this example's graph.
        context.policy().m_allowGraphClass = [](const CClassInfo& c) {
            return &c == &demo::CTestNode::GetStaticClassInfo() ||
                   &c == &demo::CWeightedNode::GetStaticClassInfo();
        };
        auto& format = serialization::format<serialization::CText>();
        std::stringstream file;
        serialization::write_graph(file, a, format, context);
        std::cout << file.str();
        auto graph = serialization::read_graph(file, format, context);
        auto& root = dynamic_cast<demo::CTestNode&>(graph.root());
        auto& target = dynamic_cast<demo::CWeightedNode&>(*root.m_neighbours.at(0));
        if (graph.size() != 2 || root.m_neighbours[1] != &target ||
            target.m_neighbours[0] != &root || target.m_weight != 7)
            throw std::runtime_error("graph identity lost");
        editor::CSession editor;
        editor.bind("root", root);
        editor.bind("target", target);
        editor.select(root);
        editor.followPath("neighbours", {0});
        editor.edit("weight", 9);
        editor.undo();
        if (target.m_weight != 7)
            throw std::runtime_error("undo failed");
        if (argc > 1 && std::string_view(argv_ptr[1]) == "--inspect") {
            metadata::CSnapshot snapshot;
            snapshot.attach(editor);
            editor::CStreamBackend backend(std::cin, std::cout);
            editor.present(backend);
        }
        std::cout << "Graph identity preserved\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
