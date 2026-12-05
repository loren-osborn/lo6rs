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
struct CSized : CObject {
    static inline int live = 0;
    std::uint32_t width;
    int value = 7;
    std::string pixels;
    explicit CSized(std::uint32_t n = 1) : width(n) {
        ++live;
    }
    CSized(const CSized& other)
        : CObject(other), width(other.width), value(other.value), pixels(other.pixels) {
        ++live;
    }
    CSized& operator=(const CSized&) = default;
    ~CSized() override {
        --live;
    }
    LO6RS_DECLARE_CLASS(CSized, CObject);
};
struct CHolder : CObject {
    std::shared_ptr<CSized> child = std::make_shared<CSized>(3);
    CSized embedded;
    std::shared_ptr<CSized> absent;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSized, "Sized", "Sized")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 100));
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CSized, CUnknownSized, "UnknownSized", "Unknown Sized")
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY(child, "Child", shared_object_type<CSized>());
LO6RS_PROPERTY(embedded, "Embedded", object_type<CSized>());
LO6RS_PROPERTY(absent, "Absent", shared_object_type<CSized>());
LO6RS_END_CLASS()
struct CWrongRuntimeBridge : CObject {
    const CClassInfo& descriptor;
    explicit CWrongRuntimeBridge(const CClassInfo& cls) : descriptor(cls) {}
    const CClassInfo& classInfo() const override {
        return descriptor;
    }
};
static bool wrong_runtime_bridge = false;
static int factory_calls = 0;
void CParameterizedTree::treeParametersWrite(std::ostream& out, const CObject& object,
                                              const CContext& c) {
    if (auto sized = dynamic_cast<const CSized*>(&object)) {
        if (!sized->width || sized->width > c.m_maxCollection)
            throw CError("invalid construction width");
        CCodec<std::uint32_t, CBinary>::write(out, sized->width, c);
    }
}
std::unique_ptr<CObject>
CParameterizedTree::treeConstructRead(std::istream& in, const CClassInfo& cls, const CContext& c) {
    ++factory_calls;
    if (wrong_runtime_bridge && cls.name().m_programmatic == "ParameterizedRuntime")
        return std::make_unique<CWrongRuntimeBridge>(cls);
    if (&cls != &CSized::staticClassInfo())
        return cls.create();
    auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<CHolder>();
    if (!width || width > c.m_maxCollection)
        throw CError("invalid construction width");
    return std::make_unique<CSized>(width);
}
void CParameterizedTree::treeEmbeddedParametersRead(std::istream& in, CObject& object,
                                                      const CContext& c) {
    if (auto sized = dynamic_cast<CSized*>(&object)) {
        if (c.m_field.m_name != "Embedded" || !c.m_field.m_pProperty)
            throw CError("missing embedded field context");
        auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
        if (!width || width > c.m_maxCollection)
            throw CError("invalid embedded width");
        sized->width = width;
    }
}
// Synthetic body framing: width bytes before reflected fields and a trailer.
static int bodyMode = 0;
void CSpecializedTree::treeBodyWrite(std::ostream& out, const CObject& object, const CContext& c,
                                      const std::function<void()>& reflected) {
    auto sized = dynamic_cast<const CSized*>(&object);
    if (sized) {
        if (sized->pixels.size() != sized->width || sized->width > c.m_maxCollection)
            throw CError("invalid pixel payload");
        out.write(sized->pixels.data(), sized->pixels.size());
    }
    if (bodyMode == 1)
        return;
    if (bodyMode == 4) {
        try {
            reflected();
        } catch (const std::exception&) {
            return;
        }
    } else
        reflected();
    if (bodyMode == 2)
        reflected();
    if (bodyMode == 3) {
        try {
            reflected();
        } catch (const CError&) {
        }
    }
    if (sized)
        out.put('!');
}
void CSpecializedTree::treeBodyRead(std::istream& in, CObject& object, const CContext& c,
                                     const std::function<void()>& reflected) {
    auto sized = dynamic_cast<CSized*>(&object);
    if (sized) {
        if (sized->width > c.m_maxCollection)
            throw CError("invalid pixel payload");
        sized->pixels.resize(sized->width);
        if (!in.read(sized->pixels.data(), sized->pixels.size()))
            throw CError("truncated pixels");
    }
    if (bodyMode == 1)
        return;
    if (bodyMode == 4) {
        try {
            reflected();
        } catch (const std::exception&) {
            return;
        }
    } else
        reflected();
    if (bodyMode == 2)
        reflected();
    if (bodyMode == 3) {
        try {
            reflected();
        } catch (const CError&) {
        }
    }
    if (sized && in.get() != '!')
        throw CError("invalid body trailer");
}
static void specialized_body_tests() {
    const auto& f = format<CSpecializedTree>();
    CSized source(4);
    source.pixels = std::string("a\0b\xff", 4);
    const std::string expected =
        std::string("\5\0\0\0Sized\4\0\0\0", 13) + source.pixels + std::string("\7\0\0\0!", 5);
    std::ostringstream out;
    write_tree(out, source, f);
    CHECK(out.str() == expected);
    auto read = [&](const std::string& bytes, CContext c = {}) {
        std::istringstream in(bytes);
        return read_tree(in, f, c);
    };
    auto copy = std::dynamic_pointer_cast<CSized>(read(expected));
    CHECK(copy && copy->width == 4 && copy->pixels == source.pixels && copy->value == 7);
    auto live = CSized::live;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        THROWS(read(expected.substr(0, i)));
        CHECK(CSized::live == live);
    }
    auto bad = expected;
    bad.back() = '?';
    THROWS(read(bad));
    CHECK(CSized::live == live);
    CContext limited;
    limited.m_maxGraphBytes = expected.size() - 1;
    THROWS(read(expected, limited));
    std::ostringstream bounded;
    THROWS(write_tree(bounded, source, f, limited));
    CHECK(bounded.str().empty());
    for (int mode : {1, 2, 3}) {
        bodyMode = mode;
        std::ostringstream staged;
        THROWS(write_tree(staged, source, f));
        CHECK(staged.str().empty());
        THROWS(read(expected));
        CHECK(CSized::live == live);
    }
    bodyMode = 4;
    bad = expected;
    bad[17] = static_cast<char>(101); // ordinary reflected value, not the pixels
    THROWS(read(bad));
    CHECK(CSized::live == live);
    bodyMode = 0;
    CHolder holder;
    holder.child->pixels = "abc";
    holder.embedded.pixels = "z";
    std::ostringstream nested;
    write_tree(nested, holder, f);
    auto roundtrip = std::dynamic_pointer_cast<CHolder>(read(nested.str()));
    CHECK(roundtrip && roundtrip->child->pixels == "abc" && roundtrip->embedded.pixels == "z" &&
          !roundtrip->absent);
    const CObject* roots[] = {&source, &holder};
    auto bytes = encode_tree_section(roots, f);
    CHECK(bytes == expected + nested.str());
    std::istringstream in(bytes + "tail");
    auto forest = read_tree_section(in, bytes.size(), f);
    CHECK(forest.size() == 2 && in.peek() == 't');
    source.pixels.clear();
    std::ostringstream invalid;
    THROWS(write_tree(invalid, source, f));
    CHECK(invalid.str().empty());
}
int main() {
    try {
        const auto& f = format<CParameterizedTree>();
        CSized source(4);
        std::string expected("\5\0\0\0Sized\4\0\0\0\7\0\0\0", 17);
        std::ostringstream out;
        write_tree(out, source, f);
        CHECK(out.str() == expected);
        auto read = [&](std::string bytes, CContext c = {},
                        const CClassInfo& base = CObject::staticClassInfo()) {
            std::istringstream in(std::move(bytes));
            return read_tree(in, f, c, base);
        };
        {
            auto copy = std::dynamic_pointer_cast<CSized>(read(expected));
            CHECK(copy && copy->width == 4 && copy->value == 7);
        }
        CHECK(CSized::live == 1);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            THROWS(read(expected.substr(0, i)));
            CHECK(CSized::live == 1);
        }
        for (unsigned width : {0, 98, 99}) {
            auto bad = expected;
            bad[9] = static_cast<char>(width);
            THROWS(read(bad));
            CHECK(CSized::live == 1);
        }
        auto bad_value = expected;
        bad_value[13] = char(101);
        bool invalid_value = false;
        try {
            (void)read(bad_value);
        } catch (const std::out_of_range&) {
            invalid_value = true;
        }
        CHECK(invalid_value);
        CHECK(CSized::live == 1);
        CContext denied;
        denied.m_allowGraphClass = [](const CClassInfo&) { return false; };
        auto before = factory_calls;
        THROWS(read(expected, denied));
        THROWS(read(expected, {}, CHolder::staticClassInfo()));
        CHECK(factory_calls == before);
        CContext limited;
        limited.m_maxCollection = 3;
        THROWS(read(expected, limited));
        std::ostringstream no_partial;
        THROWS(write_tree(no_partial, source, f, limited));
        CHECK(no_partial.str().empty());
        CContext byte_limited;
        byte_limited.m_maxGraphBytes = expected.size() - 1;
        THROWS(read(expected, byte_limited));
        CHECK(CSized::live == 1);
        std::ostringstream over_budget;
        THROWS(write_tree(over_budget, source, f, byte_limited));
        CHECK(over_budget.str().empty());
        std::stringstream regular;
        write_tree(regular, source, format<CBinary>());
        auto ordinary = std::dynamic_pointer_cast<CSized>(read_tree(regular, format<CBinary>()));
        CHECK(ordinary && ordinary->width == 1 && ordinary->value == 7);
        CHolder holder;
        holder.embedded.width = 6;
        std::ostringstream nested;
        write_tree(nested, holder, f);
        const std::string expected_holder = std::string(
            "\6\0\0\0Holder\5\0\0\0Sized\3\0\0\0\7\0\0\0\5\0\0\0Sized\6\0\0\0\7\0\0\0\0\0\0\0", 48);
        CHECK(nested.str() == expected_holder);
        const auto nested_calls = factory_calls;
        auto nested_copy = std::dynamic_pointer_cast<CHolder>(read(expected_holder));
        CHECK(factory_calls == nested_calls + 2); // root + owned child, not embedded/null
        CHECK(nested_copy && nested_copy->child->width == 3 && nested_copy->child->value == 7 &&
              nested_copy->embedded.width == 6 && !nested_copy->absent);
        const auto live = CSized::live;
        for (std::size_t i = 0; i < expected_holder.size(); ++i) {
            THROWS(read(expected_holder.substr(0, i)));
            CHECK(CSized::live == live);
        }
        const CObject* roots[] = {&source, &holder};
        auto bytes = encode_tree_section(roots, f);
        CHECK(bytes == expected + expected_holder);
        std::istringstream section(bytes + "payload");
        auto decoded = read_tree_section(section, bytes.size(), f);
        CHECK(decoded.size() == 2 && section.peek() == 'p');
        // A consumer factory must not evade authoritative runtime layout
        // validation just by returning the advertised class descriptor.
        auto definition = std::make_unique<CRuntimeDefinedClass>(
            CName{"ParameterizedRuntime", "Parameterized runtime"}, &CObject::staticClassInfo());
        definition->addRuntimeProperty(CName{"value", "Value"}, integer_type<int>());
        const auto* descriptor = definition.get();
        register_runtime_class(std::move(definition), [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefinedObject>(cls);
        });
        const auto& runtime_class = *descriptor;
        auto runtime = runtime_class.create();
        runtime_class.property("value").set(*runtime, 42);
        std::ostringstream runtime_out;
        write_tree(runtime_out, *runtime, f);
        auto runtime_copy = read(runtime_out.str());
        CHECK(&runtime_copy->classInfo() == &runtime_class &&
              runtime_class.property("value").get<int>(*runtime_copy) == 42);
        wrong_runtime_bridge = true;
        bool bad_bridge = false;
        try {
            (void)read(runtime_out.str());
        } catch (const std::logic_error& e) {
            bad_bridge =
                std::string_view(e.what()).find("runtime-defined bridge") != std::string_view::npos;
        }
        wrong_runtime_bridge = false;
        CHECK(bad_bridge);
        specialized_body_tests();
        std::cout << "parameterized tree tests passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
