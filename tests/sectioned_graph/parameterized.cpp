#include "fixture.hpp"

static int g_factoryCalls = 0;
static int g_bodyMode = 0;
void CParameterizedGraph::graphParametersWrite(std::ostream& s, const CObject& o, const CContext&) {
    detail::put(s, static_cast<char>(dynamic_cast<const CSectionNode&>(o).m_width));
}
std::unique_ptr<CObject>
CParameterizedGraph::graphConstructRead(std::istream& s, const CClassInfo& cls, const CContext&) {
    ++g_factoryCalls;
    auto width = static_cast<std::uint8_t>(detail::get(s));
    if (&cls != &CSectionNode::GetStaticClassInfo() || !width)
        throw CLegacyException("invalid width or class");
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<CSectionNode>(std::uint8_t{0}); // invalid preview below
    return std::make_unique<CSectionNode>(width);
}
void CParameterizedGraph::graphBodyWrite(std::ostream& s, const CObject& o, const CContext&,
                                         const std::function<void()>& next) {
    detail::put(s, static_cast<char>(dynamic_cast<const CSectionNode&>(o).m_width ^ 0x55));
    if (g_bodyMode != 1)
        next();
    if (g_bodyMode == 2) {
        try {
            next();
        } catch (const CLegacyException&) {
        }
    }
    detail::put(s, 'T');
}
void CParameterizedGraph::graphBodyRead(std::istream& s, CObject& o, const CContext&,
                                        const std::function<void()>& next) {
    if (static_cast<std::uint8_t>(detail::get(s)) !=
        (dynamic_cast<CSectionNode&>(o).m_width ^ 0x55))
        throw CLegacyException("invalid preview");
    if (g_bodyMode != 1)
        next();
    if (g_bodyMode == 2) {
        try {
            next();
        } catch (const CLegacyException&) {
        }
    }
    if (detail::get(s) != 'T')
        throw CLegacyException("invalid trailer");
}
static int g_fieldMode = 0;
static char field_tag(const CContext& c) {
    LO6RS_TEST_CHECK(c.field().m_pOwner == &CSectionNode::GetStaticClassInfo() &&
                     c.field().m_pProperty && c.field().m_pType);
    if (c.field().m_name == "Value")
        return 'V';
    if (c.field().m_name == "Next")
        return 'N';
    if (c.field().m_name == "Alias")
        return 'A';
    throw CLegacyException("invalid field tag");
}
void CParameterizedGraph::fieldPayloadWrite(std::ostream& s, const CContext& c,
                                            const std::function<void()>& next) {
    auto tag = field_tag(c);
    detail::put(s, tag);
    if (g_fieldMode != 1)
        next();
    if (g_fieldMode == 2) {
        try {
            next();
        } catch (const CLegacyException&) {
        }
    }
    detail::put(s, static_cast<char>(tag + 32));
}
void CParameterizedGraph::fieldPayloadRead(std::istream& s, const CContext& c,
                                           const std::function<void()>& next) {
    auto tag = field_tag(c);
    if (detail::get(s) != tag)
        throw CLegacyException("invalid field prefix");
    if (g_fieldMode != 1)
        next();
    if (g_fieldMode == 2) {
        try {
            next();
        } catch (const CLegacyException&) {
        }
    }
    if (detail::get(s) != tag + 32)
        throw CLegacyException("invalid field suffix");
}
void parameterized_test() {
    const auto& f = format<CParameterizedGraph>();
    std::string expected;
    for (int ch : {0x53, 2,    12,   9,    0x5c, 0x56, 22,   0x76, 0x4e, 1,    0x6e,
                   0x41, 1,    0x61, 0x54, 12,   7,    0x52, 0x56, 11,   0x76, 0x4e,
                   2,    0x6e, 0x41, 2,    0x61, 0x54, 0xa7, 2,    0xa7, 1,    0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a_ptr = std::make_shared<CSectionNode>(std::uint8_t{7}),
             b_ptr = std::make_shared<CSectionNode>(std::uint8_t{9});
        a_ptr->m_value = 11;
        b_ptr->m_value = 22;
        a_ptr->m_pNext = b_ptr;
        a_ptr->m_pAlias = b_ptr.get();
        b_ptr->m_pNext = a_ptr;
        b_ptr->m_pAlias = a_ptr.get();
        std::ostringstream out;
        write_graph(out, *a_ptr, f);
        LO6RS_TEST_CHECK(out.str() == expected);
        for (int mode : {1, 2}) {
            g_bodyMode = mode;
            std::ostringstream invalid;
            LO6RS_TEST_THROWS(write_graph(invalid, *a_ptr, f));
        }
        g_bodyMode = 0;
        for (int mode : {1, 2}) {
            g_fieldMode = mode;
            std::ostringstream invalid;
            LO6RS_TEST_THROWS(write_graph(invalid, *a_ptr, f));
        }
        g_fieldMode = 0;
        a_ptr->m_pNext.reset();
        b_ptr->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    {
        std::istringstream in(expected + "tail");
        auto graph = read_graph(in, f);
        auto& a = dynamic_cast<CSectionNode&>(graph.root());
        LO6RS_TEST_CHECK(a.m_width == 7 && a.m_pNext->m_width == 9 &&
                         a.m_pNext->m_pNext.get() == &a);
        LO6RS_TEST_CHECK(a.m_value == 11 && a.m_pNext->m_value == 22 &&
                         a.m_pAlias == a.m_pNext.get());
        LO6RS_TEST_CHECK(in.get() == 't');
        std::ostringstream out;
        write_graph(out, graph, f);
        LO6RS_TEST_CHECK(out.str() == expected);
        a.m_pNext->m_pNext.reset();
    }
    LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    for (std::size_t len = 0; len < expected.size(); ++len) {
        std::istringstream in(expected.substr(0, len));
        LO6RS_TEST_THROWS(read_graph(in, f));
        LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    }
    for (auto [position, byte] :
         {std::pair{3, 0}, std::pair{3, 99}, std::pair{3, 98}, std::pair{4, 0}, std::pair{5, 0},
          std::pair{7, 0}, std::pair{14, 0}, std::pair{27, 0}}) {
        auto bad = expected;
        bad[position] = static_cast<char>(byte);
        std::istringstream in(bad);
        LO6RS_TEST_THROWS(read_graph(in, f));
        LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    }
    for (int mode : {1, 2}) {
        g_bodyMode = mode;
        std::istringstream in(expected);
        LO6RS_TEST_THROWS(read_graph(in, f));
        LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    }
    g_bodyMode = 0;
    for (int mode : {1, 2}) {
        g_fieldMode = mode;
        std::istringstream in(expected);
        LO6RS_TEST_THROWS(read_graph(in, f));
        LO6RS_TEST_CHECK(CSectionNode::sm_live == 0);
    }
    g_fieldMode = 0;
    // Direct-object failure after a successfully staged field must not commit.
    {
        CSectionNode destination;
        destination.m_value = 42;
        const char invalid[] = {'V', 1, 'v', 'N', 0, 'n', 'A', 0, '!'};
        std::istringstream in(std::string(invalid, sizeof invalid));
        LO6RS_TEST_THROWS(read_object(in, destination, f));
        LO6RS_TEST_CHECK(destination.m_value == 42 && !destination.m_pNext &&
                         !destination.m_pAlias);
    }
    CContext denied;
    denied.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
    g_factoryCalls = 0;
    std::istringstream in(expected);
    LO6RS_TEST_THROWS(read_graph(in, f, denied));
    LO6RS_TEST_CHECK(g_factoryCalls == 0);
}
