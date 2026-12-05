#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CTestNode : CObject {
    int value = 10;
    std::shared_ptr<CTestNode> child, alias;
    std::weak_ptr<CTestNode> parent;
    CTestNode* raw = nullptr;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CFuture : CTestNode {
    int extra = 42;
    LO6RS_DECLARE_CLASS(CFuture, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Merge Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Graph node")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_PROPERTY(child, "Child", shared_object_type<CTestNode>());
LO6RS_PROPERTY(alias, "Alias", shared_object_type<CTestNode>());
LO6RS_PROPERTY(parent, "Parent", weak_object_type<CTestNode>());
LO6RS_PROPERTY(raw, "Raw", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuture, "Future", "Graph future")
LO6RS_PROPERTY(extra, "Extra", integer_type<int>());
LO6RS_END_CLASS()
void replace_all(std::string& value, std::string_view from, std::string_view to) {
    for (std::size_t p = 0; (p = value.find(from, p)) != std::string::npos; p += to.size())
        value.replace(p, from.size(), to);
}
int main() {
    try {
        auto& f = format<MergeText>();
        auto root = std::make_shared<CTestNode>();
        auto child = std::make_shared<CFuture>();
        child->value = 20;
        root->child = root->alias = child;
        root->raw = child.get();
        child->parent = root;
        child->raw = root.get();
        const std::string expected = R"("Graph node" 0x00000001 {
    "Value" = 10;
    "Child" = "Graph future" 0x00000002 {
        "Value" = 20;
        "Child" = null;
        "Alias" = null;
        "Parent" = "Graph node" 0x00000001;
        "Raw" = "Graph node" 0x00000001;
        "Extra" = 42;
    };
    "Alias" = "Graph future" 0x00000002;
    "Parent" = null;
    "Raw" = "Graph future" 0x00000002;
}
)";
        std::ostringstream out;
        write_graph(out, *root, f);
        CHECK(out.str() == expected);
        auto read = [&](std::string text, CContext c = {}) {
            std::istringstream in(std::move(text));
            return read_graph(in, f, c);
        };
        auto graph = read(expected);
        auto& copy = dynamic_cast<CTestNode&>(graph.root());
        CHECK(graph.size() == 2 && copy.child == copy.alias && copy.raw == copy.child.get());
        CHECK(copy.child->parent.lock().get() == &copy && copy.child->raw == &copy);
        CHECK(dynamic_cast<CFuture&>(*copy.child).extra == 42);
        std::ostringstream again;
        write_graph(again, graph, f);
        CHECK(again.str() == expected);
        copy.value = 11;
        std::ostringstream edited;
        write_graph(edited, graph, f);
        auto wanted = expected;
        replace_all(wanted, "\"Value\" = 10;", "\"Value\" = 11;");
        CHECK(edited.str() == wanted);
        auto forward = expected;
        auto begin = forward.find("\"Graph future\" 0x00000002 {");
        auto end = forward.find("\n    };", begin) + 6;
        auto definition = forward.substr(begin, end - begin);
        forward.replace(begin, end - begin, "\"Graph future\" 0x00000002");
        auto alias = forward.find("\"Alias\" = \"Graph future\" 0x00000002;");
        forward.replace(alias + 10, std::string("\"Graph future\" 0x00000002").size(), definition);
        auto merged = read(forward);
        CHECK(dynamic_cast<CTestNode&>(merged.root()).child == dynamic_cast<CTestNode&>(merged.root()).alias);
        std::istringstream strict_forward(forward);
        auto strict_merged = read_graph_strict(strict_forward, f);
        CHECK(dynamic_cast<CTestNode&>(strict_merged.root()).child ==
              dynamic_cast<CTestNode&>(strict_merged.root()).alias);
        auto wrong = expected;
        replace_all(wrong, "\"Alias\" = \"Graph future\"", "\"Alias\" = \"Graph node\"");
        THROWS(read(wrong));
        wrong = expected;
        replace_all(wrong, "0x00000002", "0x00000001");
        THROWS(read(wrong));
        wrong = expected;
        replace_all(wrong, "\"Alias\" = \"Graph future\" 0x00000002",
                    "\"Alias\" = \"Graph future\" 0x00000003");
        THROWS(read(wrong));
        THROWS(read(expected.substr(0, expected.size() - 3)));
        auto unknown = expected;
        replace_all(unknown, "Graph future", "Missing future");
        THROWS(read(unknown));
        CContext preserve;
        preserve.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        preserve.m_unknownFields = UnknownFieldPolicy::PRESERVE;
        preserve.m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<std::shared_ptr<const CType>>{integer_type<int>()};
        };
        preserve.m_bPromoteUnknownProperties = true;
        auto recovered = read(unknown, preserve);
        auto& recovered_root = dynamic_cast<CTestNode&>(recovered.root());
        CHECK(dynamic_cast<CUnknownNode*>(recovered_root.child.get()) &&
              recovered_root.child == recovered_root.alias);
        CHECK(recovered.unknownClasses().size() == 1);
        CHECK(recovered_root.child->genericProperties().front().m_pPromoted);
        std::ostringstream exported;
        write_graph(exported, recovered, f, preserve);
        CHECK(exported.str() == unknown);
        // Normal graph writes depend only on the current live addresses, not
        // the IDs from the document that originally created the objects.
        auto surviving = std::dynamic_pointer_cast<CTestNode>(graph.sharedRoot());
        std::weak_ptr<CTestNode> removed = surviving->child;
        graph = CObjectGraph{};
        surviving->child.reset();
        surviving->alias.reset();
        surviving->raw = nullptr;
        CHECK(removed.expired());
        surviving->child = std::make_shared<CTestNode>();
        surviving->alias = surviving->child;
        CContext addressed;
        addressed.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
        std::ostringstream address_output;
        write_graph(address_output, *surviving, f, addressed);
        auto address_graph = read(address_output.str(), addressed);
        serialization::detail::CAddressIdentity32 expected_addresses;
        CHECK(address_graph.identity(0) ==
              std::to_string(expected_addresses.assign(
                  reinterpret_cast<std::uintptr_t>(static_cast<const CObject*>(surviving.get())))));
        CHECK(address_graph.identity(1) ==
              std::to_string(expected_addresses.assign(reinterpret_cast<std::uintptr_t>(
                  static_cast<const CObject*>(surviving->child.get())))));
        auto& address_root = dynamic_cast<CTestNode&>(address_graph.root());
        CHECK(address_root.child == address_root.alias && address_root.value == 11);
        // A new normal save of the reconstructed objects uses their current
        // addresses again; compare the exact allocator result, not inequality
        // with the previous IDs (which could coincidentally be the same).
        std::ostringstream resaved;
        write_graph(resaved, address_graph.root(), f, addressed);
        auto fresh = read(resaved.str(), addressed);
        serialization::detail::CAddressIdentity32 fresh_addresses;
        CHECK(fresh.identity(0) == std::to_string(fresh_addresses.assign(
                                       reinterpret_cast<std::uintptr_t>(&address_graph.root()))));
        CHECK(fresh.identity(1) ==
              std::to_string(fresh_addresses.assign(reinterpret_cast<std::uintptr_t>(
                  static_cast<const CObject*>(address_root.child.get())))));
        CHECK(dynamic_cast<CTestNode&>(fresh.root()).child == dynamic_cast<CTestNode&>(fresh.root()).alias);
        auto opaque = expected;
        opaque.insert(opaque.rfind("}\n"), R"(    "Opaque" = "Graph future" 0x00000003 {
        "Value" = 30;
        "Child" = null;
        "Alias" = null;
        "Parent" = null;
        "Raw" = null;
        "Extra" = 42;
    };
)");
        auto opaque_graph = read(opaque, preserve);
        CHECK(opaque_graph.size() == 3);
        std::ostringstream opaque_output;
        write_graph(opaque_output, opaque_graph, f, preserve);
        CHECK(opaque_output.str() == opaque);
        CContext limited;
        limited.m_maxGraphBytes = 32;
        THROWS(read(expected, limited));
        std::ostringstream too_large;
        THROWS(write_graph(too_large, *root, f, limited));
        CHECK(too_large.str().empty());
        std::cout << "merge graph PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
