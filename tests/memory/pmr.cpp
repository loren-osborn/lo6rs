#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <memory_resource>
#include <cstdint>
#include <cstdlib>
namespace probe {
std::size_t count();
std::size_t outstanding();
void fail();
bool owns(const void*);
unsigned line();
const char* file();
} // namespace probe
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            throw std::runtime_error(#x);                                                          \
    } while (false)
using namespace lo6rs;
using namespace lo6rs::serialization;
// The late destructor is registered before the first use below. It must
// still be able to allocate through the borrowed PMR resource.
struct CLateAllocation {
    ~CLateAllocation() {
        std::pmr::string s(400, 'l', memory::resource());
        if (!probe::owns(s.data()))
            std::abort();
    }
};
static CLateAllocation late;
// This object's allocation and destruction occur outside main().
static std::pmr::string startup(300, 's', memory::resource());
struct CDefaultGuard {
    std::pmr::memory_resource* previous =
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
    ~CDefaultGuard() {
        std::pmr::set_default_resource(previous);
    }
};
struct CAlternateString : CText {
    static void stringWrite(std::ostream& out, std::string_view value) {
        out.put('!');
        CText::stringWrite(out, value);
    }
    static std::string stringRead(std::istream& in, std::size_t max) {
        if (in.get() != '!')
            throw CError("missing alternate marker");
        return CText::stringRead(in, max);
    }
};
struct CSpecializedString : CText {};
namespace lo6rs::serialization {
template <> struct CCodec<std::string, CSpecializedString> {
    static void write(std::ostream& out, const std::string& value, const CContext& c) {
        out.put('@');
        CCodec<std::string, CText>::write(out, value, c);
    }
    static std::string read(std::istream& in, const CContext& c) {
        if (in.get() != '@')
            throw CError("missing specialized marker");
        return CCodec<std::string, CText>::read(in, c);
    }
};
} // namespace lo6rs::serialization
struct CLimitedString : CNativeType<std::pmr::string> {
    void validate(const void* p) const override {
        if (static_cast<const std::pmr::string*>(p)->size() > 20)
            throw std::out_of_range("string too long");
    }
};
struct alignas(128) CAligned {
    int value = 9;
};
struct CPmrSequence : CObject {
    std::pmr::vector<std::pmr::string> texts{memory::resource()};
    LO6RS_DECLARE_CLASS(CPmrSequence, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPmrSequence, "PmrSequence", "PMR sequence")
LO6RS_PROPERTY(texts, "Texts",
               (sequence_type<std::pmr::string, std::pmr::polymorphic_allocator<std::pmr::string>>(
                   value_type<std::pmr::string>())));
LO6RS_END_CLASS()
struct CTextObject : CObject {
    memory::String text;
    std::pmr::string pmr{memory::resource()};
    std::string ordinary;
    LO6RS_DECLARE_CLASS(CTextObject, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTextObject, "TextObject", "Text object")
LO6RS_PROPERTY(text, "Text", value_type<memory::String>());
LO6RS_PROPERTY(pmr, "PMR", value_type<std::pmr::string>());
LO6RS_PROPERTY(ordinary, "Ordinary", string_type());
LO6RS_END_CLASS()
static std::string sample() {
    std::string s(300, 'x');
    s[1] = '\0';
    s[2] = '\n';
    s[3] = '"';
    s[4] = '\\';
    return s;
}
template <class F> void codec_case(std::string_view test) {
    auto s = sample();
    std::stringstream ordinary, managed, pmr;
    auto text = memory::String(s);
    auto p = std::pmr::string(s, memory::resource());
    CCodec<std::string, F>::write(ordinary, s, {});
    CCodec<memory::String, F>::write(managed, text, {});
    CCodec<std::pmr::string, F>::write(pmr, p, {});
    CHECK(ordinary.str() == managed.str() && managed.str() == pmr.str());
    if (test == "roundtrip") {
        CDefaultGuard guard;
        auto a = CCodec<memory::String, F>::read(managed, {});
        auto b = CCodec<std::pmr::string, F>::read(pmr, {});
        CHECK(std::string_view(a) == s && std::string_view(b) == s && probe::owns(a.data()) &&
              probe::owns(b.data()));
        CHECK(b.get_allocator().resource() == memory::resource());
    } else if (test == "limit") {
        CContext c;
        c.m_maxString = s.size() - 1;
        bool a = false, b = false;
        try {
            (void)CCodec<memory::String, F>::read(managed, c);
        } catch (const CError&) {
            a = true;
        }
        try {
            (void)CCodec<std::pmr::string, F>::read(pmr, c);
        } catch (const CError&) {
            b = true;
        }
        CHECK(a && b);
    } else if (test == "truncated") {
        auto data = pmr.str();
        data.pop_back();
        std::stringstream input(data);
        auto before = probe::outstanding();
        bool rejected = false;
        try {
            (void)CCodec<std::pmr::string, F>::read(input, {});
        } catch (const CError&) {
            rejected = true;
        }
        CHECK(rejected && probe::outstanding() == before);
    } else if (test == "failure") {
        auto before = probe::outstanding();
        probe::fail();
        bool a = false;
        try {
            (void)CCodec<std::pmr::string, F>::read(pmr, {});
        } catch (const std::bad_alloc&) {
            a = true;
        }
        CHECK(a && probe::outstanding() == before);
    } else
        throw std::runtime_error("unknown format test");
}
int main(int argc, char** argv) {
    try {
        CHECK(argc == 2);
        std::string_view test = argv[1];
        if (test == "startup") {
            CHECK(startup.size() == 300 && probe::owns(startup.data()));
            CHECK(startup.get_allocator().resource() == memory::resource());
        } else if (test == "default_unchanged") {
            CDefaultGuard guard;
            CHECK(std::pmr::get_default_resource() == std::pmr::null_memory_resource());
            std::pmr::string s(300, 'x', memory::resource());
            CHECK(probe::owns(s.data()));
            CHECK(std::pmr::get_default_resource() == std::pmr::null_memory_resource());
        } else if (test == "alignment") {
            auto before = probe::outstanding();
            {
                std::pmr::vector<CAligned> v(memory::resource());
                v.resize(10);
                CHECK(probe::owns(v.data()) &&
                      reinterpret_cast<std::uintptr_t>(v.data()) % alignof(CAligned) == 0 &&
                      v[9].value == 9);
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "zero") {
            auto before = probe::outstanding();
            auto* r = memory::resource();
            auto p = r->allocate(0, 128);
            CHECK(p && reinterpret_cast<std::uintptr_t>(p) % 128 == 0);
            r->deallocate(p, 0, 128);
            CHECK(probe::outstanding() == before);
        } else if (test == "nested") {
            auto before = probe::outstanding();
            {
                CDefaultGuard guard;
                std::pmr::vector<std::pmr::string> v(memory::resource());
                v.emplace_back(300, 'a');
                v.emplace_back(500, 'b');
                CHECK(probe::owns(v.data()) && probe::owns(v[0].data()) &&
                      probe::owns(v[1].data()));
                CHECK(v[0].get_allocator().resource() == memory::resource());
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "equality") {
            auto* r = memory::resource();
            CHECK(r->is_equal(*memory::resource()));
            CHECK(!r->is_equal(*std::pmr::new_delete_resource()));
        } else if (test == "pool") {
            auto before = probe::outstanding();
            {
                std::pmr::monotonic_buffer_resource pool(memory::resource());
                std::pmr::string s(10000, 'p', &pool);
                CHECK(s.size() == 10000 && probe::outstanding() > before);
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "failure") {
            std::pmr::string s(300, 'x', memory::resource());
            auto before = probe::outstanding();
            probe::fail();
            bool failed = false;
            try {
                s.reserve(s.capacity() + 500);
            } catch (const std::bad_alloc&) {
                failed = true;
            }
            CHECK(failed && s.size() == 300 && s.front() == 'x' && probe::outstanding() == before);
        } else if (test == "reflected") {
            CDefaultGuard guard;
            auto s = sample();
            CTextObject a;
            a.text.assign(s);
            a.pmr.assign(s);
            a.ordinary = s;
            for (auto f : formats()) {
                std::stringstream out;
                write_object(out, a, *f);
                CTextObject b;
                read_object(out, b, *f);
                CHECK(std::string_view(b.text) == s && std::string_view(b.pmr) == s &&
                      b.ordinary == s);
                CHECK(probe::owns(b.text.data()) && probe::owns(b.pmr.data()));
                CHECK(b.pmr.get_allocator().resource() == memory::resource());
            }
        } else if (test == "editor") {
            CDefaultGuard guard;
            CTextObject a;
            a.text.assign(400, 'a');
            a.pmr.assign(400, 'a');
            editor::CSession e;
            e.select(a);
            e.edit("text", memory::String(500, 'b'));
            CHECK(a.text.size() == 500 && probe::owns(a.text.data()));
            CHECK(e.undo() && a.text.size() == 400 && probe::owns(a.text.data()));
            CHECK(e.redo() && a.text.size() == 500);
            e.edit("pmr", std::pmr::string(500, 'b', memory::resource()));
            CHECK(a.pmr.size() == 500 && probe::owns(a.pmr.data()));
            CHECK(e.undo() && a.pmr.size() == 400 && probe::owns(a.pmr.data()));
            CHECK(e.redo() && a.pmr.size() == 500);
        } else if (test == "validation") {
            CDefaultGuard guard;
            auto t = make_type<CLimitedString>();
            std::pmr::string current(15, 'c', memory::resource());
            for (bool with_current : {false, true}) {
                std::stringstream in;
                CCodec<std::string, CText>::write(in, std::string(100, 'a'), {});
                bool failed = false;
                try {
                    if (with_current)
                        (void)t->readValue(in, &current, format<CText>(), {});
                    else
                        (void)t->readDefault(in, format<CText>(), {});
                } catch (const std::out_of_range&) {
                    failed = true;
                }
                CHECK(failed && current.size() == 15);
            }
        } else if (test == "owned_names") {
            auto before = probe::outstanding();
            {
                auto s = sample();
                CName n(s, s);
                CHECK(probe::owns(n.m_programmatic.data()) && probe::owns(n.m_human.data()));
                auto copy = n;
                CHECK(copy == n && probe::owns(copy.m_programmatic.data()) &&
                      probe::owns(copy.m_human.data()));
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "opaque_spelling") {
            auto before = probe::outstanding();
            {
                std::string raw(500, 'q');
                std::stringstream in("\"" + raw + "\";");
                auto value = CText::readGeneric(in, {});
                CHECK(value.m_children.size() == 1 && probe::owns(value.m_children[0].m_spelling.data()));
                CHECK(value.render() == "\"" + raw + "\"");
                auto copy = value;
                CHECK(copy == value && probe::owns(copy.m_children[0].m_spelling.data()));
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "opaque_metadata") {
            auto before = probe::outstanding();
            {
                std::string key(300, 'K'), space(300, ' '), raw(400, 'x');
                std::string document = "{\"Text\" = \"\";\"PMR\" = \"\";\"Ordinary\" = \"\";" +
                                       space + "\"" + key + "\" = \"" + raw + "\";" + space + "}\n";
                std::stringstream in(document);
                CContext c;
                c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
                CTextObject o;
                read_object(in, o, format<CLegacyText>(), c);
                auto& g = *o.genericData();
                CHECK(probe::owns(g.m_properties[0].m_key.data()) &&
                      probe::owns(g.m_properties[0].m_headerSpelling.data()) &&
                      probe::owns(g.m_order.back().data()));
                auto& layout = g.m_layout->m_fields.at(memory::String(key));
                CHECK(probe::owns(layout.m_prefix.data()) && probe::owns(layout.m_header.data()) &&
                      probe::owns(g.m_layout->m_closing.data()));
                std::stringstream out;
                write_object(out, o, format<CLegacyText>());
                CHECK(out.str() == document);
                editor::CSession e(nullptr, nullptr, &format<CLegacyText>());
                e.select(o);
                e.eraseGeneric(key);
                CHECK(e.undo());
                std::stringstream restored;
                write_object(restored, o, format<CLegacyText>());
                CHECK(restored.str() == document);
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "pmr_sequence") {
            CDefaultGuard guard;
            CPmrSequence a;
            a.texts.emplace_back(300, 'a');
            a.texts.emplace_back(400, 'b');
            for (auto f : formats()) {
                std::stringstream in;
                write_object(in, a, *f);
                CPmrSequence b;
                read_object(in, b, *f);
                CHECK(b.texts == a.texts && probe::owns(b.texts.data()) &&
                      probe::owns(b.texts[1].data()));
                CHECK(b.texts.get_allocator().resource() == memory::resource());
            }
            editor::CSession e;
            e.select(a);
            e.editElement("texts", 0, std::pmr::string(500, 'c', memory::resource()));
            CHECK(a.texts[0].size() == 500 && probe::owns(a.texts[0].data()));
            CHECK(e.undo() && a.texts[0].size() == 300);
            CHECK(e.redo() && a.texts[0].size() == 500);
            e.insertElement("texts", 1, std::pmr::string(600, 'd', memory::resource()));
            CHECK(a.texts.size() == 3 && a.texts[1].size() == 600 &&
                  probe::owns(a.texts[1].data()));
            CHECK(e.undo() && a.texts.size() == 2);
        } else if (test == "pmr_sequence_destination") {
            CDefaultGuard guard;
            std::pmr::monotonic_buffer_resource pool(memory::resource());
            using V = std::pmr::vector<std::pmr::string>;
            auto t =
                sequence_type<std::pmr::string, std::pmr::polymorphic_allocator<std::pmr::string>>(
                    value_type<std::pmr::string>());
            V a(memory::resource()), b(&pool);
            a.emplace_back(300, 'a');
            for (auto f : formats()) {
                std::stringstream in;
                t->write(in, &a, *f, {});
                t->read(in, &b, *f, {});
                CHECK(a == b && b.get_allocator().resource() == &pool &&
                      b[0].get_allocator().resource() == &pool);
                std::stringstream direct;
                write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *f, direct, a, {});
                auto decoded =
                    read_dispatch<V>(static_cast<ConfiguredFormats*>(nullptr), *f, direct, {});
                CHECK(decoded == a && decoded.get_allocator().resource() == memory::resource() &&
                      probe::owns(decoded[0].data()));
            }
        } else if (test == "location") {
            auto* r = memory::resource();
            auto p = r->allocate(64, alignof(int));
            CHECK(probe::line() > 0 && std::string_view(probe::file()).size() > 0);
            r->deallocate(p, 64, alignof(int));
        } else if (test == "custom_format")
            codec_case<CAlternateString>("roundtrip");
        else if (test == "custom_specialization")
            codec_case<CSpecializedString>("roundtrip");
        else if (test == "scripting") {
            CDefaultGuard guard;
            CTextObject a;
            scripting::CSession session;
            auto id = session.bind(a);
            auto s = sample();
            session.set(id, "text", s);
            session.set(id, "pmr", s);
            CHECK(std::get<std::string>(session.get(id, "text")) == s &&
                  std::get<std::string>(session.get(id, "pmr")) == s);
            CHECK(probe::owns(a.text.data()) && probe::owns(a.pmr.data()));
        } else if (test == "localization") {
            auto before = probe::outstanding();
            {
                auto s = sample();
                localization::CLocalizedString key(s, s);
                CHECK(probe::owns(key.source().data()) && probe::owns(key.context()->data()));
                auto copy = key;
                CHECK(copy == key && probe::owns(copy.source().data()) &&
                      probe::owns(copy.context()->data()));
                localization::CLanguagePack pack;
                pack.add(key, s);
                CHECK(pack.translate(key) == s);
                for (auto f : formats()) {
                    std::stringstream out;
                    pack.write(out, *f);
                    localization::CLanguagePack next;
                    next.read(out, *f);
                    CHECK(next.translate(key) == s);
                }
            }
            CHECK(probe::outstanding() == before);
        } else if (test == "destination_resource") {
            std::pmr::monotonic_buffer_resource pool(memory::resource());
            CTextObject a;
            a.pmr.assign(300,
                         'a'); // direct descriptor read must preserve a caller-selected resource
            std::pmr::string target(100, 'b', &pool);
            auto t = value_type<std::pmr::string>();
            std::stringstream in;
            CCodec<std::pmr::string, CText>::write(in, a.pmr, {});
            t->read(in, &target, format<CText>(), {});
            CHECK(target == a.pmr && target.get_allocator().resource() == &pool);
        } else if (test.starts_with("text."))
            codec_case<CText>(test.substr(5));
        else if (test.starts_with("binary."))
            codec_case<CBinary>(test.substr(7));
        else if (test.starts_with("wire."))
            codec_case<CWire>(test.substr(5));
        else
            return 2;
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
