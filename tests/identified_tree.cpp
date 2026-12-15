#include <lo6rs/lo6rs.hpp>
#include <iostream>

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)

template <class Operation> void reject(Operation&& operation) {
    bool rejected_bool = false;
    try {
        operation();
    } catch (const CLegacyException&) {
        rejected_bool = true;
    }
    LO6RS_TEST_CHECK(rejected_bool);
}

struct CTestNode : CObject {
    int m_value = 7;
    std::shared_ptr<CTestNode> m_pChild, m_pOther;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_pOther, "other", "Other", shared_object_type<CTestNode>());
LO6RS_END_CLASS()

static CContext document_context() {
    CContext c;
    c.formatState() = std::make_shared<std::uint32_t>(0);
    return c;
}

int main() try {
    CTestNode root, second;
    root.m_pChild = std::make_shared<CTestNode>();
    root.m_pChild->m_value = 8;
    second.m_value = 9;
    const auto& f = format<CIdentifiedTree>();
    const CObject* roots[]{&root, &second};
    auto bytes = encode_tree_section(roots, f, document_context());
    std::string expected;
    auto u32 = [&](std::uint32_t n) {
        for (unsigned i = 0; i < 4; ++i)
            expected += static_cast<char>((n >> (8 * i)) & 255);
    };
    auto definition = [&](unsigned id, unsigned value) {
        u32(4);
        expected += "Node";
        u32(id);
        u32(value);
    };
    definition(1, 7);
    const auto child_offset = expected.size();
    definition(2, 8);
    u32(0); // null child
    u32(0); // null other
    u32(0); // root's null other
    definition(3, 9);
    u32(0);
    u32(0);
    LO6RS_TEST_CHECK(bytes == expected);
    std::istringstream input(bytes + "!");
    auto forest = read_tree_section_strict(input, bytes.size(), f, document_context());
    LO6RS_TEST_CHECK(forest.size() == 2 && input.rdbuf()->sgetc() == '!');
    auto& copy = dynamic_cast<CTestNode&>(*forest[0]);
    LO6RS_TEST_CHECK(copy.m_value == 7 && copy.m_pChild && copy.m_pChild->m_value == 8 &&
                     !copy.m_pOther);
    LO6RS_TEST_CHECK(!copy.m_pChild->m_pChild && !copy.m_pChild->m_pOther);
    LO6RS_TEST_CHECK(dynamic_cast<CTestNode&>(*forest[1]).m_value == 9);
    auto bad = bytes;
    bad[child_offset + 8] = 1; // duplicate serialized definition ID
    std::istringstream duplicated(bad);
    reject([&] { (void)read_tree_section_strict(duplicated, bad.size(), f, document_context()); });
    bad = bytes;
    bad[child_offset + 8] = 0;
    std::istringstream zero(bad);
    reject([&] { (void)read_tree_section_strict(zero, bad.size(), f, document_context()); });
    // IDs do not change topology: the core still rejects a repeated native
    // object, even when the physical header would assign it a different ID.
    root.m_pOther = root.m_pChild;
    std::ostringstream rejected;
    rejected << "prefix";
    reject([&] { write_tree(rejected, root, f, document_context()); });
    LO6RS_TEST_CHECK(rejected.str() == "prefix");
    root.m_pOther.reset();
    const CObject* aliased[]{&root, root.m_pChild.get()};
    reject([&] { (void)encode_tree_section(aliased, f, document_context()); });
    std::ostringstream missing_state;
    reject([&] { write_tree(missing_state, root, f); });
    LO6RS_TEST_CHECK(missing_state.str().empty());
    std::istringstream missing_input(bytes);
    reject([&] { (void)read_tree_strict(missing_input, f); });
    std::cout << "identified tree PASS\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
