#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught_bool = false;                                                                  \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CTestNode : CObject {
    int m_value = 10;
    std::shared_ptr<CTestNode> m_pChild, m_pAlias;
    std::weak_ptr<CTestNode> m_pParent;
    CTestNode* m_pRaw = nullptr;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CFuture : CTestNode {
    int m_extra = 42;
    LO6RS_DECLARE_CLASS(CFuture, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Merge Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Graph node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pParent, "parent", "Parent", weak_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pRaw, "raw", "Raw", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuture, "Future", "Graph future")
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", integer_type<int>());
LO6RS_END_CLASS()
void replace_all(std::string& value, std::string_view from, std::string_view to) {
    for (std::size_t p = 0; (p = value.find(from, p)) != std::string::npos; p += to.size())
        value.replace(p, from.size(), to);
}
int main() {
    try {
        auto& f = format<CText>();
        auto root_ptr = std::make_shared<CTestNode>();
        auto child_ptr = std::make_shared<CFuture>();
        child_ptr->m_value = 20;
        root_ptr->m_pChild = root_ptr->m_pAlias = child_ptr;
        root_ptr->m_pRaw = child_ptr.get();
        child_ptr->m_pParent = root_ptr;
        child_ptr->m_pRaw = root_ptr.get();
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
        write_graph(out, *root_ptr, f);
        LO6RS_TEST_CHECK(out.str() == expected);
        auto read = [&](std::string text, CContext c = {}) {
            std::istringstream in(std::move(text));
            return read_graph(in, f, c);
        };
        auto graph = read(expected);
        auto& copy = dynamic_cast<CTestNode&>(graph.root());
        LO6RS_TEST_CHECK(graph.size() == 2 && copy.m_pChild == copy.m_pAlias &&
                         copy.m_pRaw == copy.m_pChild.get());
        LO6RS_TEST_CHECK(copy.m_pChild->m_pParent.lock().get() == &copy &&
                         copy.m_pChild->m_pRaw == &copy);
        LO6RS_TEST_CHECK(dynamic_cast<CFuture&>(*copy.m_pChild).m_extra == 42);
        std::ostringstream again;
        write_graph(again, graph, f);
        LO6RS_TEST_CHECK(again.str() == expected);
        copy.m_value = 11;
        std::ostringstream edited;
        write_graph(edited, graph, f);
        auto wanted = expected;
        replace_all(wanted, "\"Value\" = 10;", "\"Value\" = 11;");
        LO6RS_TEST_CHECK(edited.str() == wanted);
        auto forward = expected;
        auto begin = forward.find("\"Graph future\" 0x00000002 {");
        auto end = forward.find("\n    };", begin) + 6;
        auto definition = forward.substr(begin, end - begin);
        forward.replace(begin, end - begin, "\"Graph future\" 0x00000002");
        auto alias = forward.find("\"Alias\" = \"Graph future\" 0x00000002;");
        forward.replace(alias + 10, std::string("\"Graph future\" 0x00000002").size(), definition);
        auto merged = read(forward);
        LO6RS_TEST_CHECK(dynamic_cast<CTestNode&>(merged.root()).m_pChild ==
                         dynamic_cast<CTestNode&>(merged.root()).m_pAlias);
        std::istringstream strict_forward(forward);
        auto strict_merged = read_graph_strict(strict_forward, f);
        LO6RS_TEST_CHECK(dynamic_cast<CTestNode&>(strict_merged.root()).m_pChild ==
                         dynamic_cast<CTestNode&>(strict_merged.root()).m_pAlias);
        auto wrong = expected;
        replace_all(wrong, "\"Alias\" = \"Graph future\"", "\"Alias\" = \"Graph node\"");
        LO6RS_TEST_THROWS(read(wrong));
        wrong = expected;
        replace_all(wrong, "0x00000002", "0x00000001");
        LO6RS_TEST_THROWS(read(wrong));
        wrong = expected;
        replace_all(wrong, "\"Alias\" = \"Graph future\" 0x00000002",
                    "\"Alias\" = \"Graph future\" 0x00000003");
        LO6RS_TEST_THROWS(read(wrong));
        LO6RS_TEST_THROWS(read(expected.substr(0, expected.size() - 3)));
        auto unknown = expected;
        replace_all(unknown, "Graph future", "Missing future");
        LO6RS_TEST_THROWS(read(unknown));
        CContext preserve;
        preserve.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        preserve.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        preserve.policy().m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<std::shared_ptr<const CType>>{integer_type<int>()};
        };
        preserve.policy().m_bPromoteUnknownProperties = true;
        auto recovered = read(unknown, preserve);
        auto& recovered_root = dynamic_cast<CTestNode&>(recovered.root());
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownNode*>(recovered_root.m_pChild.get()) &&
                         recovered_root.m_pChild == recovered_root.m_pAlias);
        LO6RS_TEST_CHECK(recovered.unknownClasses().size() == 1);
        LO6RS_TEST_CHECK(recovered_root.m_pChild->genericProperties().front().m_pPromoted);
        std::ostringstream exported;
        write_graph(exported, recovered, f, preserve);
        LO6RS_TEST_CHECK(exported.str() == unknown);
        // Normal graph writes depend only on the current live addresses, not
        // the IDs from the document that originally created the objects.
        auto surviving_ptr = std::dynamic_pointer_cast<CTestNode>(graph.sharedRoot());
        std::weak_ptr<CTestNode> removed_ptr = surviving_ptr->m_pChild;
        graph = CObjectGraph{};
        surviving_ptr->m_pChild.reset();
        surviving_ptr->m_pAlias.reset();
        surviving_ptr->m_pRaw = nullptr;
        LO6RS_TEST_CHECK(removed_ptr.expired());
        surviving_ptr->m_pChild = std::make_shared<CTestNode>();
        surviving_ptr->m_pAlias = surviving_ptr->m_pChild;
        CContext addressed;
        addressed.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
        std::ostringstream address_output;
        write_graph(address_output, *surviving_ptr, f, addressed);
        auto address_graph = read(address_output.str(), addressed);
        serialization::detail::CAddressIdentity32 expected_addresses;
        LO6RS_TEST_CHECK(address_graph.identity(0) ==
                         std::to_string(expected_addresses.assign(reinterpret_cast<std::uintptr_t>(
                             static_cast<const CObject*>(surviving_ptr.get())))));
        LO6RS_TEST_CHECK(address_graph.identity(1) ==
                         std::to_string(expected_addresses.assign(reinterpret_cast<std::uintptr_t>(
                             static_cast<const CObject*>(surviving_ptr->m_pChild.get())))));
        auto& address_root = dynamic_cast<CTestNode&>(address_graph.root());
        LO6RS_TEST_CHECK(address_root.m_pChild == address_root.m_pAlias &&
                         address_root.m_value == 11);
        // A new normal save of the reconstructed objects uses their current
        // addresses again; compare the exact allocator result, not inequality
        // with the previous IDs (which could coincidentally be the same).
        std::ostringstream resaved;
        write_graph(resaved, address_graph.root(), f, addressed);
        auto fresh = read(resaved.str(), addressed);
        serialization::detail::CAddressIdentity32 fresh_addresses;
        LO6RS_TEST_CHECK(fresh.identity(0) ==
                         std::to_string(fresh_addresses.assign(
                             reinterpret_cast<std::uintptr_t>(&address_graph.root()))));
        LO6RS_TEST_CHECK(fresh.identity(1) ==
                         std::to_string(fresh_addresses.assign(reinterpret_cast<std::uintptr_t>(
                             static_cast<const CObject*>(address_root.m_pChild.get())))));
        LO6RS_TEST_CHECK(dynamic_cast<CTestNode&>(fresh.root()).m_pChild ==
                         dynamic_cast<CTestNode&>(fresh.root()).m_pAlias);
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
        LO6RS_TEST_CHECK(opaque_graph.size() == 3);
        std::ostringstream opaque_output;
        write_graph(opaque_output, opaque_graph, f, preserve);
        LO6RS_TEST_CHECK(opaque_output.str() == opaque);
        CContext limited;
        limited.limits().m_maxGraphBytes = 32;
        LO6RS_TEST_THROWS(read(expected, limited));
        std::ostringstream too_large;
        LO6RS_TEST_THROWS(write_graph(too_large, *root_ptr, f, limited));
        LO6RS_TEST_CHECK(too_large.str().empty());
        std::cout << "merge graph PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
