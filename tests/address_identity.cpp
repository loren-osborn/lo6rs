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
        } catch (const CError&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CTestNode : CObject {
    std::shared_ptr<CTestNode> m_pChild, m_pAlias;
    std::weak_ptr<CTestNode> m_pParent;
    CTestNode* m_pRaw = nullptr;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
struct CFuture : CTestNode {
    int m_extra = 42;
    CTestNode* m_pHidden = nullptr;
    LO6RS_DECLARE_CLASS(CFuture, CTestNode);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Address Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Address Node")
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pAlias, "alias", "Alias", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pParent, "parent", "Parent", weak_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pRaw, "raw", "Raw", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuture, "Future", "Future Address Node")
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pHidden, "hidden", "Hidden", object_pointer_type<CTestNode>());
LO6RS_END_CLASS()
int main() {
    try {
        serialization::detail::CAddressIdentity32 allocator;
        CHECK(allocator.assign(0x0000000100000002ull) == 3);
        CHECK(allocator.assign(0x0000000200000001ull) == 4); // same folded value
        CHECK(allocator.assign(0x0000000100000001ull) == 1); // zero is reserved
        allocator.reserve(UINT32_MAX);
        CHECK(allocator.assign(UINT32_MAX) == 2); // wraps, skips zero and occupied ids
        THROWS(allocator.reserve(0));
        THROWS(allocator.reserve(3));
        auto root = std::make_shared<CTestNode>();
        auto child = std::make_shared<CFuture>();
        root->m_pChild = root->m_pAlias = child;
        root->m_pRaw = root.get();
        child->m_pParent = root;
        child->m_pRaw = root.get();
        CContext c;
        c.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
        for (auto f : formats()) {
            std::stringstream s;
            write_graph(s, *root, *f, c);
            auto bytes = s.str();
            auto graph = read_graph(s, *f, c);
            auto& r = dynamic_cast<CTestNode&>(graph.root());
            CHECK(r.m_pChild && r.m_pAlias == r.m_pChild && r.m_pRaw == &r &&
                  r.m_pChild->m_pParent.lock().get() == &r && r.m_pChild->m_pRaw == &r);
            CHECK(dynamic_cast<CFuture&>(*r.m_pChild).m_extra == 42);
            CHECK(graph.size() == 2 && graph.identity(0) != graph.identity(1));
            serialization::detail::CAddressIdentity32 expected;
            CHECK(graph.identity(0) ==
                  std::to_string(expected.assign(
                      reinterpret_cast<std::uintptr_t>(static_cast<CObject*>(root.get())))));
            CHECK(graph.identity(1) ==
                  std::to_string(expected.assign(
                      reinterpret_cast<std::uintptr_t>(static_cast<CObject*>(child.get())))));
            std::stringstream again;
            write_graph(again, graph, *f, c);
            CHECK(again.str() == bytes);
            std::stringstream concat;
            write_graph(concat, *root, *f, c);
            write_graph(concat, *root, *f, c);
            CHECK(read_graph(concat, *f, c).size() == 2 && read_graph(concat, *f, c).size() == 2);
            if (f == &format<CLegacyText>()) {
                auto unknown = bytes;
                unknown.replace(unknown.find("Future Address Node"), 19,
                                "Unrecognized Address Node");
                auto preserve = c;
                preserve.m_unknownClasses = UnknownClassPolicy::PRESERVE;
                std::istringstream u(unknown);
                auto g = read_graph(u, *f, preserve);
                auto& n = dynamic_cast<CTestNode&>(g.root());
                CHECK(dynamic_cast<CUnknownNode*>(n.m_pChild.get()) && n.m_pChild == n.m_pAlias &&
                      n.m_pChild->m_pParent.lock().get() == &n);
                std::stringstream round;
                write_graph(round, g, *f, preserve);
                CHECK(round.str() == unknown);
                std::stringstream wrong;
                THROWS(write_graph(wrong, g, *f));
                auto table = bytes.find("\"Identities\"");
                CHECK(table != std::string::npos);
                auto duplicate = bytes;
                auto first = duplicate.find(graph.identity(0), duplicate.find('[', table));
                CHECK(first != std::string::npos);
                auto pos = duplicate.find(graph.identity(1), first + graph.identity(0).size());
                CHECK(pos != std::string::npos);
                duplicate.replace(pos, graph.identity(1).size(), graph.identity(0));
                std::istringstream dup(duplicate);
                THROWS(read_graph(dup, *f, c));
                auto wrong_count = bytes;
                auto count = wrong_count.find('[', table) + 1;
                wrong_count.replace(count, 1, "3");
                std::istringstream count_input(wrong_count);
                THROWS(read_graph(count_input, *f, c));
                auto zero = bytes;
                pos = first;
                zero.replace(pos, graph.identity(0).size(), "0");
                std::istringstream z(zero);
                THROWS(read_graph(z, *f, c));
            }
        }
        // An opaque unknown class may be the only reference to another record.
        // Preserve both IDs even when an edited graph discovers another node.
        CTestNode hidden;
        child->m_pHidden = &hidden;
        std::stringstream hidden_bytes;
        write_graph(hidden_bytes, *root, format<CLegacyText>(), c);
        auto opaque = hidden_bytes.str();
        opaque.replace(opaque.find("Future Address Node"), 19, "Unrecognized Address Node");
        auto preserve = c;
        preserve.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        std::istringstream opaque_input(opaque);
        auto g = read_graph(opaque_input, format<CLegacyText>(), preserve);
        CHECK(g.size() == 3);
        std::stringstream unchanged;
        write_graph(unchanged, g, format<CLegacyText>(), preserve);
        CHECK(unchanged.str() == opaque);
        auto& g_root = dynamic_cast<CTestNode&>(g.root());
        auto new_node = std::make_shared<CTestNode>();
        g_root.m_pAlias = new_node;
        std::stringstream extended;
        write_graph(extended, g, format<CLegacyText>(), preserve);
        auto extended_graph = read_graph(extended, format<CLegacyText>(), preserve);
        CHECK(extended_graph.size() == 4);
        for (std::size_t i = 0; i < g.size(); ++i)
            CHECK(extended_graph.identity(i) == g.identity(i));
        CHECK(extended_graph.identity(3) != g.identity(0) &&
              extended_graph.identity(3) != g.identity(1) &&
              extended_graph.identity(3) != g.identity(2));
        // Replacing an actual reference with an unbound nonzero token is rejected.
        auto invalid_ref = opaque;
        auto raw = invalid_ref.find("\"Raw\" = ");
        CHECK(raw != std::string::npos);
        raw += std::string("\"Raw\" = ").size();
        auto end = invalid_ref.find(';', raw);
        std::uint32_t missing_id = 1;
        while (std::to_string(missing_id) == g.identity(0) ||
               std::to_string(missing_id) == g.identity(1) ||
               std::to_string(missing_id) == g.identity(2))
            ++missing_id;
        invalid_ref.replace(raw, end - raw, std::to_string(missing_id));
        std::istringstream invalid_input(invalid_ref);
        THROWS(read_graph(invalid_input, format<CLegacyText>(), preserve));
        // The packed binary reference itself is a four-byte unsigned token, not a string.
        CContext bound = c;
        bound.bind("305419896", *root);
        std::stringstream direct;
        CCodec<CTestNode*, CBinary>::write(direct, root.get(), bound);
        CHECK(direct.str() == std::string("\x78\x56\x34\x12", 4));
        CHECK(CCodec<CTestNode*, CBinary>::read(direct, bound) == root.get());
        std::stringstream null;
        CCodec<CTestNode*, CBinary>::write(null, nullptr, bound);
        CHECK(null.str() == std::string(4, '\0') &&
              CCodec<CTestNode*, CBinary>::read(null, bound) == nullptr);
        for (auto bad : {"0", "01", "4294967296", "-1", "x"}) {
            CContext invalid = c;
            invalid.bind(bad, *root);
            std::stringstream out;
            THROWS(CCodec<CTestNode*, CBinary>::write(out, root.get(), invalid));
        }
        std::stringstream missing(std::string("\x01\0\0\0", 4));
        THROWS(CCodec<CTestNode*, CBinary>::read(missing, bound));
        std::cout << "address identity PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
