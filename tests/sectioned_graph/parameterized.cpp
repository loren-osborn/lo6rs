#include "fixture.hpp"

static int factory_calls = 0;
static int bodyMode = 0;
void CParameterizedGraph::graphParametersWrite(std::ostream& s, const CObject& o, const CContext&) {
    detail::put(s, static_cast<char>(dynamic_cast<const CSectionNode&>(o).width));
}
std::unique_ptr<CObject>
CParameterizedGraph::graphConstructRead(std::istream& s, const CClassInfo& cls, const CContext&) {
    ++factory_calls;
    auto width = static_cast<std::uint8_t>(detail::get(s));
    if (&cls != &CSectionNode::staticClassInfo() || !width)
        throw CError("invalid width or class");
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<CSectionNode>(std::uint8_t{0}); // invalid preview below
    return std::make_unique<CSectionNode>(width);
}
void CParameterizedGraph::graphBodyWrite(std::ostream& s, const CObject& o, const CContext&,
                                          const std::function<void()>& next) {
    detail::put(s, static_cast<char>(dynamic_cast<const CSectionNode&>(o).width ^ 0x55));
    if (bodyMode != 1)
        next();
    if (bodyMode == 2) {
        try {
            next();
        } catch (const CError&) {
        }
    }
    detail::put(s, 'T');
}
void CParameterizedGraph::graphBodyRead(std::istream& s, CObject& o, const CContext&,
                                         const std::function<void()>& next) {
    if (static_cast<std::uint8_t>(detail::get(s)) != (dynamic_cast<CSectionNode&>(o).width ^ 0x55))
        throw CError("invalid preview");
    if (bodyMode != 1)
        next();
    if (bodyMode == 2) {
        try {
            next();
        } catch (const CError&) {
        }
    }
    if (detail::get(s) != 'T')
        throw CError("invalid trailer");
}
static int field_mode = 0;
static char field_tag(const CContext& c) {
    CHECK(c.m_field.m_pOwner == &CSectionNode::staticClassInfo() && c.m_field.m_pProperty && c.m_field.m_pType);
    if (c.m_field.m_name == "Value")
        return 'V';
    if (c.m_field.m_name == "Next")
        return 'N';
    if (c.m_field.m_name == "Alias")
        return 'A';
    throw CError("invalid field tag");
}
void CParameterizedGraph::fieldPayloadWrite(std::ostream& s, const CContext& c,
                                             const std::function<void()>& next) {
    auto tag = field_tag(c);
    detail::put(s, tag);
    if (field_mode != 1)
        next();
    if (field_mode == 2) {
        try {
            next();
        } catch (const CError&) {
        }
    }
    detail::put(s, static_cast<char>(tag + 32));
}
void CParameterizedGraph::fieldPayloadRead(std::istream& s, const CContext& c,
                                            const std::function<void()>& next) {
    auto tag = field_tag(c);
    if (detail::get(s) != tag)
        throw CError("invalid field prefix");
    if (field_mode != 1)
        next();
    if (field_mode == 2) {
        try {
            next();
        } catch (const CError&) {
        }
    }
    if (detail::get(s) != tag + 32)
        throw CError("invalid field suffix");
}
void parameterized_test() {
    const auto& f = format<CParameterizedGraph>();
    std::string expected;
    for (int ch : {0x53, 2,    12,   9,    0x5c, 0x56, 22,   0x76, 0x4e, 1,    0x6e,
                   0x41, 1,    0x61, 0x54, 12,   7,    0x52, 0x56, 11,   0x76, 0x4e,
                   2,    0x6e, 0x41, 2,    0x61, 0x54, 0xa7, 2,    0xa7, 1,    0x45})
        expected.push_back(static_cast<char>(ch));
    {
        auto a = std::make_shared<CSectionNode>(std::uint8_t{7}),
             b = std::make_shared<CSectionNode>(std::uint8_t{9});
        a->value = 11;
        b->value = 22;
        a->next = b;
        a->alias = b.get();
        b->next = a;
        b->alias = a.get();
        std::ostringstream out;
        write_graph(out, *a, f);
        CHECK(out.str() == expected);
        for (int mode : {1, 2}) {
            bodyMode = mode;
            std::ostringstream invalid;
            THROWS(write_graph(invalid, *a, f));
        }
        bodyMode = 0;
        for (int mode : {1, 2}) {
            field_mode = mode;
            std::ostringstream invalid;
            THROWS(write_graph(invalid, *a, f));
        }
        field_mode = 0;
        a->next.reset();
        b->next.reset();
    }
    CHECK(CSectionNode::live == 0);
    {
        std::istringstream in(expected + "tail");
        auto graph = read_graph(in, f);
        auto& a = dynamic_cast<CSectionNode&>(graph.root());
        CHECK(a.width == 7 && a.next->width == 9 && a.next->next.get() == &a);
        CHECK(a.value == 11 && a.next->value == 22 && a.alias == a.next.get());
        CHECK(in.get() == 't');
        std::ostringstream out;
        write_graph(out, graph, f);
        CHECK(out.str() == expected);
        a.next->next.reset();
    }
    CHECK(CSectionNode::live == 0);
    for (std::size_t len = 0; len < expected.size(); ++len) {
        std::istringstream in(expected.substr(0, len));
        THROWS(read_graph(in, f));
        CHECK(CSectionNode::live == 0);
    }
    for (auto [position, byte] :
         {std::pair{3, 0}, std::pair{3, 99}, std::pair{3, 98}, std::pair{4, 0}, std::pair{5, 0},
          std::pair{7, 0}, std::pair{14, 0}, std::pair{27, 0}}) {
        auto bad = expected;
        bad[position] = static_cast<char>(byte);
        std::istringstream in(bad);
        THROWS(read_graph(in, f));
        CHECK(CSectionNode::live == 0);
    }
    for (int mode : {1, 2}) {
        bodyMode = mode;
        std::istringstream in(expected);
        THROWS(read_graph(in, f));
        CHECK(CSectionNode::live == 0);
    }
    bodyMode = 0;
    for (int mode : {1, 2}) {
        field_mode = mode;
        std::istringstream in(expected);
        THROWS(read_graph(in, f));
        CHECK(CSectionNode::live == 0);
    }
    field_mode = 0;
    // Direct-object failure after a successfully staged field must not commit.
    {
        CSectionNode destination;
        destination.value = 42;
        const char invalid[] = {'V', 1, 'v', 'N', 0, 'n', 'A', 0, '!'};
        std::istringstream in(std::string(invalid, sizeof invalid));
        THROWS(read_object(in, destination, f));
        CHECK(destination.value == 42 && !destination.next && !destination.alias);
    }
    CContext denied;
    denied.m_allowGraphClass = [](const CClassInfo&) { return false; };
    factory_calls = 0;
    std::istringstream in(expected);
    THROWS(read_graph(in, f, denied));
    CHECK(factory_calls == 0);
}
