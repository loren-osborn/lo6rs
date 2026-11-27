// Build and run lo6rs_graph_demo. Add --inspect for the stream metadata editor.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/metadata.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
namespace demo {
struct Node : CObject {
    std::string label;
    std::vector<Node*> neighbours;
    LO6RS_DECLARE_CLASS(Node, CObject);
};
struct WeightedNode : Node {
    int weight = 1;
    LO6RS_DECLARE_CLASS(WeightedNode, Node);
};
} // namespace demo
LO6RS_DEFINE_UNKNOWN_OBJECT(demo::Node, UnknownNode, "Unknown Node")
LO6RS_BEGIN_CLASS(demo::Node, "Graph Node")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(neighbours, "Neighbours",
               sequence_type<demo::Node*>(object_pointer_type<demo::Node>()));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(demo::WeightedNode, "Weighted Node")
LO6RS_PROPERTY(weight, "Weight", integer_type<int>(1, 100));
LO6RS_PROFILE_NAMED("old", "Historical Node", "old::Vertex", "Vertex", {{"weight", "Cost"}});
LO6RS_END_CLASS()
int main(int argc, char** argv) {
    try {
        demo::Node a;
        demo::WeightedNode b;
        a.label = "Start";
        b.label = "Target";
        b.weight = 7;
        a.neighbours = {&b, &b};
        b.neighbours = {&a};
        serialization::Context context;
        // Limit factory use when loading externally supplied data. Only these two
        // classes are valid for this example's graph.
        context.allow_graph_class = [](const CClassInfo& c) {
            return &c == &demo::Node::static_class_info() ||
                   &c == &demo::WeightedNode::static_class_info();
        };
        auto& format = serialization::format<serialization::Text>();
        std::stringstream file;
        serialization::write_graph(file, a, format, context);
        std::cout << file.str();
        auto graph = serialization::read_graph(file, format, context);
        auto& root = dynamic_cast<demo::Node&>(graph.root());
        auto& target = dynamic_cast<demo::WeightedNode&>(*root.neighbours.at(0));
        if (graph.size() != 2 || root.neighbours[1] != &target || target.neighbours[0] != &root ||
            target.weight != 7)
            throw std::runtime_error("graph identity lost");
        editor::Session editor;
        editor.bind("root", root);
        editor.bind("target", target);
        editor.select(root);
        editor.follow_path("neighbours", {0});
        editor.edit("weight", 9);
        editor.undo();
        if (target.weight != 7)
            throw std::runtime_error("undo failed");
        if (argc > 1 && std::string_view(argv[1]) == "--inspect") {
            metadata::Snapshot snapshot;
            snapshot.attach(editor);
            editor::StreamBackend backend(std::cin, std::cout);
            editor.present(backend);
        }
        std::cout << "Graph identity preserved\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
