#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

struct CRollbackNode : CObject {
    static inline int sm_living = 0;
    static inline int sm_failedRestores = 0;
    static inline bool sm_bBlockRestore = false;
    std::shared_ptr<CRollbackNode> m_pNext;
    int m_marker = 0;
    CRollbackNode() {
        ++sm_living;
    }
    ~CRollbackNode() override {
        --sm_living;
    }
    LO6RS_DECLARE_CLASS(CRollbackNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CRollbackNode, CUnknownRollbackNode, "UnknownRollbackNode",
                                  "Unknown Rollback Node")
LO6RS_BEGIN_CLASS_NAMED(CRollbackNode, "RollbackNode", "Rollback Node")
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", shared_object_type<CRollbackNode>());
builder_ptr->addManagedProperty(CName{"marker", "Marker"}, &CRollbackNode::m_marker,
                                integer_type<int>(), [](CRollbackNode& node, const int& value) {
                                    if (CRollbackNode::sm_bBlockRestore && node.m_marker == 1 &&
                                        value == 0) {
                                        ++CRollbackNode::sm_failedRestores;
                                        throw std::runtime_error("injected restoration failure");
                                    }
                                    node.m_marker = value;
                                });
LO6RS_END_CLASS()

int main() try {
    std::string bytes;
    {
        auto a_ptr = std::make_shared<CRollbackNode>();
        auto b_ptr = std::make_shared<CRollbackNode>();
        a_ptr->m_pNext = b_ptr;
        b_ptr->m_pNext = a_ptr;
        a_ptr->m_marker = b_ptr->m_marker = 1;
        std::ostringstream out;
        write_graph(out, *a_ptr, format<CLegacyText>());
        bytes = out.str();
        b_ptr->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    {
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<CLegacyText>());
        auto& a = dynamic_cast<CRollbackNode&>(graph.root());
        LO6RS_TEST_CHECK(a.m_pNext->m_pNext.get() == &a && a.m_marker == 1 &&
                         a.m_pNext->m_marker == 1);
        a.m_pNext->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CRollbackNode::sm_living == 0);
    // Fail the outer graph close after both bodies acquired owning edges.
    auto end = bytes.find_last_not_of(" \t\r\n");
    LO6RS_TEST_CHECK(end != std::string::npos && bytes[end] == '}');
    bytes.erase(end);
    for (bool fail_restore_bool : {false, true}) {
        CRollbackNode::sm_bBlockRestore = fail_restore_bool;
        bool rejected_bool = false;
        try {
            std::istringstream in(bytes);
            (void)read_graph(in, format<CLegacyText>());
        } catch (const CError& e) {
            rejected_bool = true;
            if (fail_restore_bool) {
                LO6RS_TEST_CHECK(std::string_view(e.what()).find("graph rollback failed") !=
                                 std::string_view::npos);
                bool nested_bool = false;
                try {
                    std::rethrow_if_nested(e);
                } catch (const CError&) {
                    nested_bool = true;
                }
                LO6RS_TEST_CHECK(nested_bool);
            }
        }
        LO6RS_TEST_CHECK(rejected_bool && CRollbackNode::sm_living == 0);
        LO6RS_TEST_CHECK(CRollbackNode::sm_failedRestores == (fail_restore_bool ? 2 : 0));
    }
    std::cout << "graph rollback PASS\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
