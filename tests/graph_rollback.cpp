#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct RollbackNode : CObject {
    static inline int living = 0;
    static inline int failed_restores = 0;
    static inline bool block_restore = false;
    std::shared_ptr<RollbackNode> next;
    int marker = 0;
    RollbackNode() {
        ++living;
    }
    ~RollbackNode() override {
        --living;
    }
    LO6RS_DECLARE_CLASS(RollbackNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(RollbackNode, UnknownRollbackNode, "Unknown Rollback Node")
LO6RS_BEGIN_CLASS(RollbackNode, "Rollback Node")
LO6RS_PROPERTY(next, "Next", shared_object_type<RollbackNode>());
builder->addManagedProperty(CName{"marker", "Marker"}, &RollbackNode::marker, integer_type<int>(),
                              [](RollbackNode& node, const int& value) {
                                  if (RollbackNode::block_restore && node.marker == 1 &&
                                      value == 0) {
                                      ++RollbackNode::failed_restores;
                                      throw std::runtime_error("injected restoration failure");
                                  }
                                  node.marker = value;
                              });
LO6RS_END_CLASS()

int main() try {
    std::string bytes;
    {
        auto a = std::make_shared<RollbackNode>();
        auto b = std::make_shared<RollbackNode>();
        a->next = b;
        b->next = a;
        a->marker = b->marker = 1;
        std::ostringstream out;
        write_graph(out, *a, format<CLegacyText>());
        bytes = out.str();
        b->next.reset();
    }
    CHECK(RollbackNode::living == 0);
    {
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<CLegacyText>());
        auto& a = dynamic_cast<RollbackNode&>(graph.root());
        CHECK(a.next->next.get() == &a && a.marker == 1 && a.next->marker == 1);
        a.next->next.reset();
    }
    CHECK(RollbackNode::living == 0);
    // Fail the outer graph close after both bodies acquired owning edges.
    auto end = bytes.find_last_not_of(" \t\r\n");
    CHECK(end != std::string::npos && bytes[end] == '}');
    bytes.erase(end);
    for (bool fail_restore : {false, true}) {
        RollbackNode::block_restore = fail_restore;
        bool rejected = false;
        try {
            std::istringstream in(bytes);
            (void)read_graph(in, format<CLegacyText>());
        } catch (const CError& e) {
            rejected = true;
            if (fail_restore) {
                CHECK(std::string_view(e.what()).find("graph rollback failed") !=
                      std::string_view::npos);
                bool nested = false;
                try {
                    std::rethrow_if_nested(e);
                } catch (const CError&) {
                    nested = true;
                }
                CHECK(nested);
            }
        }
        CHECK(rejected && RollbackNode::living == 0);
        CHECK(RollbackNode::failed_restores == (fail_restore ? 2 : 0));
    }
    std::cout << "graph rollback PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
