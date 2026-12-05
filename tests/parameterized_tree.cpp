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
struct Sized : CObject {
    static inline int live = 0;
    std::uint32_t width;
    int value = 7;
    std::string pixels;
    explicit Sized(std::uint32_t n = 1) : width(n) {
        ++live;
    }
    Sized(const Sized& other)
        : CObject(other), width(other.width), value(other.value), pixels(other.m_pixels) {
        ++live;
    }
    Sized& operator=(const Sized&) = default;
    ~Sized() override {
        --live;
    }
    LO6RS_DECLARE_CLASS(Sized, CObject);
};
struct Holder : CObject {
    std::shared_ptr<Sized> child = std::make_shared<Sized>(3);
    Sized embedded;
    std::shared_ptr<Sized> absent;
    LO6RS_DECLARE_CLASS(Holder, CObject);
};
LO6RS_BEGIN_CLASS(Sized, "Sized")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 100));
LO6RS_END_CLASS()
LO6RS_DEFINE_UNKNOWN_OBJECT(Sized, UnknownSized, "Unknown Sized")
LO6RS_BEGIN_CLASS(Holder, "Holder")
LO6RS_PROPERTY(child, "Child", shared_object_type<Sized>());
LO6RS_PROPERTY(embedded, "Embedded", object_type<Sized>());
LO6RS_PROPERTY(absent, "Absent", shared_object_type<Sized>());
LO6RS_END_CLASS()
struct WrongRuntimeBridge : CObject {
    const CClassInfo& descriptor;
    explicit WrongRuntimeBridge(const CClassInfo& cls) : descriptor(cls) {}
    const CClassInfo& classInfo() const override {
        return descriptor;
    }
};
static bool wrong_runtime_bridge = false;
static int factory_calls = 0;
void ParameterizedTree::tree_parameters_write(std::ostream& out, const CObject& object,
                                              const CContext& c) {
    if (auto sized = dynamic_cast<const Sized*>(&object)) {
        if (!sized->width || sized->width > c.m_maxCollection)
            throw CError("invalid construction width");
        CCodec<std::uint32_t, CBinary>::write(out, sized->width, c);
    }
}
std::unique_ptr<CObject>
ParameterizedTree::tree_construct_read(std::istream& in, const CClassInfo& cls, const CContext& c) {
    ++factory_calls;
    if (wrong_runtime_bridge && cls.name().m_programmatic == "ParameterizedRuntime")
        return std::make_unique<WrongRuntimeBridge>(cls);
    if (&cls != &Sized::staticClassInfo())
        return cls.create();
    auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
    if (width == 99)
        return {};
    if (width == 98)
        return std::make_unique<Holder>();
    if (!width || width > c.m_maxCollection)
        throw CError("invalid construction width");
    return std::make_unique<Sized>(width);
}
void ParameterizedTree::tree_embedded_parameters_read(std::istream& in, CObject& object,
                                                      const CContext& c) {
    if (auto sized = dynamic_cast<Sized*>(&object)) {
        if (c.field.name != "Embedded" || !c.field.property)
            throw CError("missing embedded field context");
        auto width = CCodec<std::uint32_t, CBinary>::read(in, c);
        if (!width || width > c.m_maxCollection)
            throw CError("invalid embedded width");
        sized->width = width;
    }
}
// Synthetic body framing: width bytes before reflected fields and a trailer.
static int bodyMode = 0;
void SpecializedTree::tree_body_write(std::ostream& out, const CObject& object, const CContext& c,
                                      const std::function<void()>& reflected) {
    auto sized = dynamic_cast<const Sized*>(&object);
    if (sized) {
        if (sized->m_pixels.size() != sized->width || sized->width > c.m_maxCollection)
            throw CError("invalid pixel payload");
        out.write(sized->m_pixels.data(), sized->m_pixels.size());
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
void SpecializedTree::tree_body_read(std::istream& in, CObject& object, const CContext& c,
                                     const std::function<void()>& reflected) {
    auto sized = dynamic_cast<Sized*>(&object);
    if (sized) {
        if (sized->width > c.m_maxCollection)
            throw CError("invalid pixel payload");
        sized->m_pixels.resize(sized->width);
        if (!in.read(sized->m_pixels.data(), sized->m_pixels.size()))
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
    const auto& f = format<SpecializedTree>();
    Sized source(4);
    source.m_pixels = std::string("a\0b\xff", 4);
    const std::string expected =
        std::string("\5\0\0\0Sized\4\0\0\0", 13) + source.m_pixels + std::string("\7\0\0\0!", 5);
    std::ostringstream out;
    write_tree(out, source, f);
    CHECK(out.str() == expected);
    auto read = [&](const std::string& bytes, CContext c = {}) {
        std::istringstream in(bytes);
        return read_tree(in, f, c);
    };
    auto copy = std::dynamic_pointer_cast<Sized>(read(expected));
    CHECK(copy && copy->width == 4 && copy->m_pixels == source.m_pixels && copy->value == 7);
    auto live = Sized::live;
    for (std::size_t i = 0; i < expected.size(); ++i) {
        THROWS(read(expected.substr(0, i)));
        CHECK(Sized::live == live);
    }
    auto bad = expected;
    bad.back() = '?';
    THROWS(read(bad));
    CHECK(Sized::live == live);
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
        CHECK(Sized::live == live);
    }
    bodyMode = 4;
    bad = expected;
    bad[17] = static_cast<char>(101); // ordinary reflected value, not the pixels
    THROWS(read(bad));
    CHECK(Sized::live == live);
    bodyMode = 0;
    Holder holder;
    holder.child->m_pixels = "abc";
    holder.embedded.m_pixels = "z";
    std::ostringstream nested;
    write_tree(nested, holder, f);
    auto roundtrip = std::dynamic_pointer_cast<Holder>(read(nested.str()));
    CHECK(roundtrip && roundtrip->child->m_pixels == "abc" && roundtrip->embedded.m_pixels == "z" &&
          !roundtrip->absent);
    const CObject* roots[] = {&source, &holder};
    auto bytes = encode_tree_section(roots, f);
    CHECK(bytes == expected + nested.str());
    std::istringstream in(bytes + "tail");
    auto forest = read_tree_section(in, bytes.size(), f);
    CHECK(forest.size() == 2 && in.peek() == 't');
    source.m_pixels.clear();
    std::ostringstream invalid;
    THROWS(write_tree(invalid, source, f));
    CHECK(invalid.str().empty());
}
int main() {
    try {
        const auto& f = format<ParameterizedTree>();
        Sized source(4);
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
            auto copy = std::dynamic_pointer_cast<Sized>(read(expected));
            CHECK(copy && copy->width == 4 && copy->value == 7);
        }
        CHECK(Sized::live == 1);
        for (std::size_t i = 0; i < expected.size(); ++i) {
            THROWS(read(expected.substr(0, i)));
            CHECK(Sized::live == 1);
        }
        for (unsigned width : {0, 98, 99}) {
            auto bad = expected;
            bad[9] = static_cast<char>(width);
            THROWS(read(bad));
            CHECK(Sized::live == 1);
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
        CHECK(Sized::live == 1);
        CContext denied;
        denied.m_allowGraphClass = [](const CClassInfo&) { return false; };
        auto before = factory_calls;
        THROWS(read(expected, denied));
        THROWS(read(expected, {}, Holder::staticClassInfo()));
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
        CHECK(Sized::live == 1);
        std::ostringstream over_budget;
        THROWS(write_tree(over_budget, source, f, byte_limited));
        CHECK(over_budget.str().empty());
        std::stringstream regular;
        write_tree(regular, source, format<CBinary>());
        auto ordinary = std::dynamic_pointer_cast<Sized>(read_tree(regular, format<CBinary>()));
        CHECK(ordinary && ordinary->width == 1 && ordinary->value == 7);
        Holder holder;
        holder.embedded.width = 6;
        std::ostringstream nested;
        write_tree(nested, holder, f);
        const std::string expected_holder = std::string(
            "\6\0\0\0Holder\5\0\0\0Sized\3\0\0\0\7\0\0\0\5\0\0\0Sized\6\0\0\0\7\0\0\0\0\0\0\0", 48);
        CHECK(nested.str() == expected_holder);
        const auto nested_calls = factory_calls;
        auto nested_copy = std::dynamic_pointer_cast<Holder>(read(expected_holder));
        CHECK(factory_calls == nested_calls + 2); // root + owned child, not embedded/null
        CHECK(nested_copy && nested_copy->child->width == 3 && nested_copy->child->value == 7 &&
              nested_copy->embedded.width == 6 && !nested_copy->absent);
        const auto live = Sized::live;
        for (std::size_t i = 0; i < expected_holder.size(); ++i) {
            THROWS(read(expected_holder.substr(0, i)));
            CHECK(Sized::live == live);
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
