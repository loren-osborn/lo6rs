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
        } catch (const CLegacyException&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CSized : CObject {
    static inline int sm_live = 0;
    std::uint32_t m_width;
    int m_value = 7;
    std::string m_pixels;
    explicit CSized(std::uint32_t n = 1) : m_width(n) {
        ++sm_live;
    }
    CSized(const CSized& other)
        : CObject(other), m_width(other.m_width), m_value(other.m_value), m_pixels(other.m_pixels) {
        ++sm_live;
    }
    CSized& operator=(const CSized&) = default;
    ~CSized() override {
        --sm_live;
    }
    LO6RS_DECLARE_CLASS(CSized, CObject);
};
struct CHolder : CObject {
    std::shared_ptr<CSized> m_pChild = std::make_shared<CSized>(3);
    CSized m_embedded;
    std::shared_ptr<CSized> m_pAbsent;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSized, "Sized", "Sized")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 100));
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CSized, CUnknownSized, "UnknownSized", "Unknown Sized")
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CSized>());
LO6RS_PROPERTY_NAMED(m_embedded, "embedded", "Embedded", object_type<CSized>());
LO6RS_PROPERTY_NAMED(m_pAbsent, "absent", "Absent", shared_object_type<CSized>());
LO6RS_END_CLASS()
struct CWrongRuntimeBridge : CObject {
    const CClassInfo& m_descriptor;
    explicit CWrongRuntimeBridge(const CClassInfo& cls) : m_descriptor(cls) {}
    const CClassInfo& GetClassInfo() const override {
        return m_descriptor;
    }
};
static bool g_bWrongRuntimeBridge = false;
static int g_factoryCalls = 0;
void CParameterizedTree::treeParametersWrite(std::ostream& out, const CObject& object,
                                             const CContext& c) {
    if (auto sized_ptr = dynamic_cast<const CSized*>(&object)) {
        if (!sized_ptr->m_width || sized_ptr->m_width > c.limits().m_maxCollection)
            throw CLegacyException("invalid construction width");
        CCodec<std::uint32_t, CBinary>::write(out, sized_ptr->m_width, c);
    }
}
std::unique_ptr<CObject>
CParameterizedTree::treeConstructRead(std::istream& in, const CClassInfo& cls, const CContext& c) {
    ++g_factoryCalls;
    if (g_bWrongRuntimeBridge && cls.name().m_programmatic == "ParameterizedRuntime")
        return std::make_unique<CWrongRuntimeBridge>(cls);
    if (&cls != &CSized::GetStaticClassInfo())
        return cls.create();
    auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<CHolder>();
    if (!width || width > c.limits().m_maxCollection)
        throw CLegacyException("invalid construction width");
    return std::make_unique<CSized>(width);
}
void CParameterizedTree::treeEmbeddedParametersRead(std::istream& in, CObject& object,
                                                    const CContext& c) {
    if (auto sized_ptr = dynamic_cast<CSized*>(&object)) {
        if (c.field().m_name != "Embedded" || !c.field().m_pProperty)
            throw CLegacyException("missing embedded field context");
        auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
        if (!width || width > c.limits().m_maxCollection)
            throw CLegacyException("invalid embedded width");
        sized_ptr->m_width = width;
    }
}
// Synthetic body framing: width bytes before reflected fields and a trailer.
static int g_bodyMode = 0;
void CSpecializedTree::treeBodyWrite(std::ostream& out, const CObject& object, const CContext& c,
                                     const std::function<void()>& reflected) {
    auto sized_ptr = dynamic_cast<const CSized*>(&object);
    if (sized_ptr) {
        if (sized_ptr->m_pixels.size() != sized_ptr->m_width ||
            sized_ptr->m_width > c.limits().m_maxCollection)
            throw CLegacyException("invalid pixel payload");
        out.write(sized_ptr->m_pixels.data(), sized_ptr->m_pixels.size());
    }
    if (g_bodyMode == 1)
        return;
    if (g_bodyMode == 4) {
        try {
            reflected();
        } catch (const std::exception&) {
            return;
        }
    } else
        reflected();
    if (g_bodyMode == 2)
        reflected();
    if (g_bodyMode == 3) {
        try {
            reflected();
        } catch (const CLegacyException&) {
        }
    }
    if (sized_ptr)
        out.put('!');
}
void CSpecializedTree::treeBodyRead(std::istream& in, CObject& object, const CContext& c,
                                    const std::function<void()>& reflected) {
    auto sized_ptr = dynamic_cast<CSized*>(&object);
    if (sized_ptr) {
        if (sized_ptr->m_width > c.limits().m_maxCollection)
            throw CLegacyException("invalid pixel payload");
        sized_ptr->m_pixels.resize(sized_ptr->m_width);
        if (!in.read(sized_ptr->m_pixels.data(), sized_ptr->m_pixels.size()))
            throw CLegacyException("truncated pixels");
    }
    if (g_bodyMode == 1)
        return;
    if (g_bodyMode == 4) {
        try {
            reflected();
        } catch (const std::exception&) {
            return;
        }
    } else
        reflected();
    if (g_bodyMode == 2)
        reflected();
    if (g_bodyMode == 3) {
        try {
            reflected();
        } catch (const CLegacyException&) {
        }
    }
    if (sized_ptr && in.get() != '!')
        throw CLegacyException("invalid body trailer");
}
static void specialized_body_tests() {
    const auto& f = format<CSpecializedTree>();
    CSized source(4);
    source.m_pixels = std::string("a\0b\xff", 4);
    const std::string expected =
        std::string("\5\0\0\0Sized\4\0\0\0", 13) + source.m_pixels + std::string("\7\0\0\0!", 5);
    std::ostringstream out;
    write_tree(out, source, f);
    LO6RS_TEST_CHECK(out.str() == expected);
    auto read = [&](const std::string& bytes, CContext c = {}) {
        std::istringstream in(bytes);
        return read_tree(in, f, c);
    };
    auto copy_ptr = std::dynamic_pointer_cast<CSized>(read(expected));
    LO6RS_TEST_CHECK(copy_ptr && copy_ptr->m_width == 4 && copy_ptr->m_pixels == source.m_pixels &&
                     copy_ptr->m_value == 7);
    auto live = CSized::sm_live;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        LO6RS_TEST_THROWS(read(expected.substr(0, i)));
        LO6RS_TEST_CHECK(CSized::sm_live == live);
    }
    auto bad = expected;
    bad.back() = '?';
    LO6RS_TEST_THROWS(read(bad));
    LO6RS_TEST_CHECK(CSized::sm_live == live);
    CContext limited;
    limited.limits().m_maxGraphBytes = expected.size() - 1;
    LO6RS_TEST_THROWS(read(expected, limited));
    std::ostringstream bounded;
    LO6RS_TEST_THROWS(write_tree(bounded, source, f, limited));
    LO6RS_TEST_CHECK(bounded.str().empty());
    for (int mode : {1, 2, 3}) {
        g_bodyMode = mode;
        std::ostringstream staged;
        LO6RS_TEST_THROWS(write_tree(staged, source, f));
        LO6RS_TEST_CHECK(staged.str().empty());
        LO6RS_TEST_THROWS(read(expected));
        LO6RS_TEST_CHECK(CSized::sm_live == live);
    }
    g_bodyMode = 4;
    bad = expected;
    bad[17] = static_cast<char>(101); // ordinary reflected value, not the pixels
    LO6RS_TEST_THROWS(read(bad));
    LO6RS_TEST_CHECK(CSized::sm_live == live);
    g_bodyMode = 0;
    CHolder holder;
    holder.m_pChild->m_pixels = "abc";
    holder.m_embedded.m_pixels = "z";
    std::ostringstream nested;
    write_tree(nested, holder, f);
    auto roundtrip_ptr = std::dynamic_pointer_cast<CHolder>(read(nested.str()));
    LO6RS_TEST_CHECK(roundtrip_ptr && roundtrip_ptr->m_pChild->m_pixels == "abc" &&
                     roundtrip_ptr->m_embedded.m_pixels == "z" && !roundtrip_ptr->m_pAbsent);
    const CObject* roots[] = {&source, &holder};
    auto bytes = encode_tree_section(roots, f);
    LO6RS_TEST_CHECK(bytes == expected + nested.str());
    std::istringstream in(bytes + "tail");
    auto forest = read_tree_section(in, bytes.size(), f);
    LO6RS_TEST_CHECK(forest.size() == 2 && in.peek() == 't');
    source.m_pixels.clear();
    std::ostringstream invalid;
    LO6RS_TEST_THROWS(write_tree(invalid, source, f));
    LO6RS_TEST_CHECK(invalid.str().empty());
}
int main() {
    try {
        const auto& f = format<CParameterizedTree>();
        CSized source(4);
        std::string expected("\5\0\0\0Sized\4\0\0\0\7\0\0\0", 17);
        std::ostringstream out;
        write_tree(out, source, f);
        LO6RS_TEST_CHECK(out.str() == expected);
        auto read = [&](std::string bytes, CContext c = {},
                        const CClassInfo& base = CObject::GetStaticClassInfo()) {
            std::istringstream in(std::move(bytes));
            return read_tree(in, f, c, base);
        };
        {
            auto copy_ptr = std::dynamic_pointer_cast<CSized>(read(expected));
            LO6RS_TEST_CHECK(copy_ptr && copy_ptr->m_width == 4 && copy_ptr->m_value == 7);
        }
        LO6RS_TEST_CHECK(CSized::sm_live == 1);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            LO6RS_TEST_THROWS(read(expected.substr(0, i)));
            LO6RS_TEST_CHECK(CSized::sm_live == 1);
        }
        for (unsigned width : {0, 98, 99}) {
            auto bad = expected;
            bad[9] = static_cast<char>(width);
            LO6RS_TEST_THROWS(read(bad));
            LO6RS_TEST_CHECK(CSized::sm_live == 1);
        }
        auto bad_value = expected;
        bad_value[13] = char(101);
        bool invalid_value_bool = false;
        try {
            (void)read(bad_value);
        } catch (const std::out_of_range&) {
            invalid_value_bool = true;
        }
        LO6RS_TEST_CHECK(invalid_value_bool);
        LO6RS_TEST_CHECK(CSized::sm_live == 1);
        CContext denied;
        denied.policy().m_allowGraphClass = [](const CClassInfo&) { return false; };
        auto before = g_factoryCalls;
        LO6RS_TEST_THROWS(read(expected, denied));
        LO6RS_TEST_THROWS(read(expected, {}, CHolder::GetStaticClassInfo()));
        LO6RS_TEST_CHECK(g_factoryCalls == before);
        CContext limited;
        limited.limits().m_maxCollection = 3;
        LO6RS_TEST_THROWS(read(expected, limited));
        std::ostringstream no_partial;
        LO6RS_TEST_THROWS(write_tree(no_partial, source, f, limited));
        LO6RS_TEST_CHECK(no_partial.str().empty());
        CContext byte_limited;
        byte_limited.limits().m_maxGraphBytes = expected.size() - 1;
        LO6RS_TEST_THROWS(read(expected, byte_limited));
        LO6RS_TEST_CHECK(CSized::sm_live == 1);
        std::ostringstream over_budget;
        LO6RS_TEST_THROWS(write_tree(over_budget, source, f, byte_limited));
        LO6RS_TEST_CHECK(over_budget.str().empty());
        std::stringstream regular;
        write_tree(regular, source, format<CBinary>());
        auto ordinary_ptr =
            std::dynamic_pointer_cast<CSized>(read_tree(regular, format<CBinary>()));
        LO6RS_TEST_CHECK(ordinary_ptr && ordinary_ptr->m_width == 1 && ordinary_ptr->m_value == 7);
        CHolder holder;
        holder.m_embedded.m_width = 6;
        std::ostringstream nested;
        write_tree(nested, holder, f);
        const std::string expected_holder = std::string(
            "\6\0\0\0Holder\5\0\0\0Sized\3\0\0\0\7\0\0\0\5\0\0\0Sized\6\0\0\0\7\0\0\0\0\0\0\0", 48);
        LO6RS_TEST_CHECK(nested.str() == expected_holder);
        const auto nested_calls = g_factoryCalls;
        auto nested_copy_ptr = std::dynamic_pointer_cast<CHolder>(read(expected_holder));
        LO6RS_TEST_CHECK(g_factoryCalls ==
                         nested_calls + 2); // root + owned child, not embedded/null
        LO6RS_TEST_CHECK(nested_copy_ptr && nested_copy_ptr->m_pChild->m_width == 3 &&
                         nested_copy_ptr->m_pChild->m_value == 7 &&
                         nested_copy_ptr->m_embedded.m_width == 6 && !nested_copy_ptr->m_pAbsent);
        const auto live = CSized::sm_live;
        for (std::size_t i = 0; i < expected_holder.size(); ++i) {
            LO6RS_TEST_THROWS(read(expected_holder.substr(0, i)));
            LO6RS_TEST_CHECK(CSized::sm_live == live);
        }
        const CObject* roots[] = {&source, &holder};
        auto bytes = encode_tree_section(roots, f);
        LO6RS_TEST_CHECK(bytes == expected + expected_holder);
        std::istringstream section(bytes + "payload");
        auto decoded = read_tree_section(section, bytes.size(), f);
        LO6RS_TEST_CHECK(decoded.size() == 2 && section.peek() == 'p');
        // A consumer factory must not evade authoritative runtime layout
        // validation just by returning the advertised class descriptor.
        auto definition_ptr = std::make_unique<CRuntimeDefinedClass>(
            CName{"ParameterizedRuntime", "Parameterized runtime"}, &CObject::GetStaticClassInfo());
        definition_ptr->addRuntimeProperty(CName{"value", "Value"}, integer_type<int>());
        const auto* descriptor_ptr = definition_ptr.get();
        register_runtime_class(std::move(definition_ptr), [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefinedObject>(cls);
        });
        const auto& runtime_class = *descriptor_ptr;
        auto runtime_ptr = runtime_class.create();
        runtime_class.property("value").set(*runtime_ptr, 42);
        std::ostringstream runtime_out;
        write_tree(runtime_out, *runtime_ptr, f);
        auto runtime_copy_ptr = read(runtime_out.str());
        LO6RS_TEST_CHECK(&runtime_copy_ptr->GetClassInfo() == &runtime_class &&
                         runtime_class.property("value").get<int>(*runtime_copy_ptr) == 42);
        g_bWrongRuntimeBridge = true;
        bool bad_bridge_bool = false;
        try {
            (void)read(runtime_out.str());
        } catch (const std::logic_error& e) {
            bad_bridge_bool =
                std::string_view(e.what()).find("runtime-defined bridge") != std::string_view::npos;
        }
        g_bWrongRuntimeBridge = false;
        LO6RS_TEST_CHECK(bad_bridge_bool);
        specialized_body_tests();
        std::cout << "parameterized tree tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
