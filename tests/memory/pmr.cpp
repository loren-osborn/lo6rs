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
#define LO6RS_TEST_CHECK(x)                                                                        \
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
static CLateAllocation g_late;
// This object's allocation and destruction occur outside main().
static std::pmr::string g_startup(300, 's', memory::resource());
struct CDefaultGuard {
    std::pmr::memory_resource* m_pPrevious =
        std::pmr::set_default_resource(std::pmr::null_memory_resource());
    ~CDefaultGuard() {
        std::pmr::set_default_resource(m_pPrevious);
    }
};
struct CAlternateString : CText {
    static void stringWrite(std::ostream& out, std::string_view value) {
        out.put('!');
        CText::stringWrite(out, value);
    }
    static std::string stringRead(std::istream& in, std::size_t max) {
        if (in.get() != '!')
            throw CLegacyException("missing alternate marker");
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
            throw CLegacyException("missing specialized marker");
        return CCodec<std::string, CText>::read(in, c);
    }
};
} // namespace lo6rs::serialization
struct CLimitedString : CNativeTypeBase<std::pmr::string> {
    void validate(const void* ptr) const override {
        if (static_cast<const std::pmr::string*>(ptr)->size() > 20)
            throw std::out_of_range("string too long");
    }
};
struct alignas(128) CAligned {
    int m_value = 9;
};
struct CPmrSequence : CObject {
    std::pmr::vector<std::pmr::string> m_texts{memory::resource()};
    LO6RS_DECLARE_CLASS(CPmrSequence, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CPmrSequence, "PmrSequence", "PMR sequence")
LO6RS_PROPERTY_NAMED(
    m_texts, "texts", "Texts",
    (sequence_type<std::pmr::string, std::pmr::polymorphic_allocator<std::pmr::string>>(
        value_type<std::pmr::string>())));
LO6RS_END_CLASS()
struct CTextObject : CObject {
    memory::String m_text;
    std::pmr::string m_pmr{memory::resource()};
    std::string m_ordinary;
    LO6RS_DECLARE_CLASS(CTextObject, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CTextObject, "TextObject", "Text object")
LO6RS_PROPERTY_NAMED(m_text, "text", "Text", value_type<memory::String>());
LO6RS_PROPERTY_NAMED(m_pmr, "pmr", "PMR", value_type<std::pmr::string>());
LO6RS_PROPERTY_NAMED(m_ordinary, "ordinary", "Ordinary", string_type());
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
    auto sample_str = sample();
    std::stringstream ordinary, managed, pmr;
    auto managed_str = memory::String(sample_str);
    auto pmr_str = std::pmr::string(sample_str, memory::resource());
    CCodec<std::string, F>::write(ordinary, sample_str, {});
    CCodec<memory::String, F>::write(managed, managed_str, {});
    CCodec<std::pmr::string, F>::write(pmr, pmr_str, {});
    LO6RS_TEST_CHECK(ordinary.str() == managed.str() && managed.str() == pmr.str());
    if (test == "roundtrip") {
        CDefaultGuard guard;
        auto managed_result = CCodec<memory::String, F>::read(managed, {});
        auto pmr_result = CCodec<std::pmr::string, F>::read(pmr, {});
        LO6RS_TEST_CHECK(std::string_view(managed_result) == sample_str &&
                         std::string_view(pmr_result) == sample_str &&
                         probe::owns(managed_result.data()) && probe::owns(pmr_result.data()));
        LO6RS_TEST_CHECK(pmr_result.get_allocator().resource() == memory::resource());
    } else if (test == "limit") {
        CContext c;
        c.limits().m_maxString = sample_str.size() - 1;
        bool managed_rejected = false, pmr_rejected = false;
        try {
            (void)CCodec<memory::String, F>::read(managed, c);
        } catch (const CLegacyException&) {
            managed_rejected = true;
        }
        try {
            (void)CCodec<std::pmr::string, F>::read(pmr, c);
        } catch (const CLegacyException&) {
            pmr_rejected = true;
        }
        LO6RS_TEST_CHECK(managed_rejected && pmr_rejected);
    } else if (test == "truncated") {
        auto encoded_str = pmr.str();
        encoded_str.pop_back();
        std::stringstream input(encoded_str);
        auto before = probe::outstanding();
        bool rejected_bool = false;
        try {
            (void)CCodec<std::pmr::string, F>::read(input, {});
        } catch (const CLegacyException&) {
            rejected_bool = true;
        }
        LO6RS_TEST_CHECK(rejected_bool && probe::outstanding() == before);
    } else if (test == "failure") {
        auto before = probe::outstanding();
        probe::fail();
        bool managed_rejected = false;
        try {
            (void)CCodec<std::pmr::string, F>::read(pmr, {});
        } catch (const std::bad_alloc&) {
            managed_rejected = true;
        }
        LO6RS_TEST_CHECK(managed_rejected && probe::outstanding() == before);
    } else
        throw std::runtime_error("unknown format test");
}
int main(int argc, char** argv_ptr) {
    try {
        LO6RS_TEST_CHECK(argc == 2);
        std::string_view test = argv_ptr[1];
        if (test == "startup") {
            LO6RS_TEST_CHECK(g_startup.size() == 300 && probe::owns(g_startup.data()));
            LO6RS_TEST_CHECK(g_startup.get_allocator().resource() == memory::resource());
        } else if (test == "default_unchanged") {
            CDefaultGuard guard;
            LO6RS_TEST_CHECK(std::pmr::get_default_resource() == std::pmr::null_memory_resource());
            std::pmr::string s(300, 'x', memory::resource());
            LO6RS_TEST_CHECK(probe::owns(s.data()));
            LO6RS_TEST_CHECK(std::pmr::get_default_resource() == std::pmr::null_memory_resource());
        } else if (test == "alignment") {
            auto before = probe::outstanding();
            {
                std::pmr::vector<CAligned> v(memory::resource());
                v.resize(10);
                LO6RS_TEST_CHECK(probe::owns(v.data()) &&
                                 reinterpret_cast<std::uintptr_t>(v.data()) % alignof(CAligned) ==
                                     0 &&
                                 v[9].m_value == 9);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "zero") {
            auto before = probe::outstanding();
            auto* r_ptr = memory::resource();
            auto ptr = r_ptr->allocate(0, 128);
            LO6RS_TEST_CHECK(ptr && reinterpret_cast<std::uintptr_t>(ptr) % 128 == 0);
            r_ptr->deallocate(ptr, 0, 128);
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "nested") {
            auto before = probe::outstanding();
            {
                CDefaultGuard guard;
                std::pmr::vector<std::pmr::string> v(memory::resource());
                v.emplace_back(300, 'a');
                v.emplace_back(500, 'b');
                LO6RS_TEST_CHECK(probe::owns(v.data()) && probe::owns(v[0].data()) &&
                                 probe::owns(v[1].data()));
                LO6RS_TEST_CHECK(v[0].get_allocator().resource() == memory::resource());
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "equality") {
            auto* r_ptr = memory::resource();
            LO6RS_TEST_CHECK(r_ptr->is_equal(*memory::resource()));
            LO6RS_TEST_CHECK(!r_ptr->is_equal(*std::pmr::new_delete_resource()));
        } else if (test == "pool") {
            auto before = probe::outstanding();
            {
                std::pmr::monotonic_buffer_resource pool(memory::resource());
                std::pmr::string s(10000, 'p', &pool);
                LO6RS_TEST_CHECK(s.size() == 10000 && probe::outstanding() > before);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "failure") {
            std::pmr::string s(300, 'x', memory::resource());
            auto before = probe::outstanding();
            probe::fail();
            bool failed_bool = false;
            try {
                s.reserve(s.capacity() + 500);
            } catch (const std::bad_alloc&) {
                failed_bool = true;
            }
            LO6RS_TEST_CHECK(failed_bool && s.size() == 300 && s.front() == 'x' &&
                             probe::outstanding() == before);
        } else if (test == "reflected") {
            CDefaultGuard guard;
            auto s = sample();
            CTextObject a;
            a.m_text.assign(s);
            a.m_pmr.assign(s);
            a.m_ordinary = s;
            for (auto f_ptr : formats()) {
                std::stringstream out;
                write_object(out, a, *f_ptr);
                CTextObject b;
                read_object(out, b, *f_ptr);
                LO6RS_TEST_CHECK(std::string_view(b.m_text) == s &&
                                 std::string_view(b.m_pmr) == s && b.m_ordinary == s);
                LO6RS_TEST_CHECK(probe::owns(b.m_text.data()) && probe::owns(b.m_pmr.data()));
                LO6RS_TEST_CHECK(b.m_pmr.get_allocator().resource() == memory::resource());
            }
        } else if (test == "editor") {
            CDefaultGuard guard;
            CTextObject a;
            a.m_text.assign(400, 'a');
            a.m_pmr.assign(400, 'a');
            editor::CSession e;
            e.select(a);
            e.edit("text", memory::String(500, 'b'));
            LO6RS_TEST_CHECK(a.m_text.size() == 500 && probe::owns(a.m_text.data()));
            LO6RS_TEST_CHECK(e.undo() && a.m_text.size() == 400 && probe::owns(a.m_text.data()));
            LO6RS_TEST_CHECK(e.redo() && a.m_text.size() == 500);
            e.edit("pmr", std::pmr::string(500, 'b', memory::resource()));
            LO6RS_TEST_CHECK(a.m_pmr.size() == 500 && probe::owns(a.m_pmr.data()));
            LO6RS_TEST_CHECK(e.undo() && a.m_pmr.size() == 400 && probe::owns(a.m_pmr.data()));
            LO6RS_TEST_CHECK(e.redo() && a.m_pmr.size() == 500);
        } else if (test == "validation") {
            CDefaultGuard guard;
            auto t_ptr = make_type<CLimitedString>();
            std::pmr::string current(15, 'c', memory::resource());
            for (bool with_current_bool : {false, true}) {
                std::stringstream in;
                CCodec<std::string, CText>::write(in, std::string(100, 'a'), {});
                bool failed_bool = false;
                try {
                    if (with_current_bool)
                        (void)t_ptr->readValue(in, &current, format<CText>(), {});
                    else
                        (void)t_ptr->readDefault(in, format<CText>(), {});
                } catch (const std::out_of_range&) {
                    failed_bool = true;
                }
                LO6RS_TEST_CHECK(failed_bool && current.size() == 15);
            }
        } else if (test == "owned_names") {
            auto before = probe::outstanding();
            {
                auto s = sample();
                CName n(s, s);
                LO6RS_TEST_CHECK(probe::owns(n.m_programmatic.data()) &&
                                 probe::owns(n.m_human.data()));
                auto copy = n;
                LO6RS_TEST_CHECK(copy == n && probe::owns(copy.m_programmatic.data()) &&
                                 probe::owns(copy.m_human.data()));
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "opaque_spelling") {
            auto before = probe::outstanding();
            {
                std::string raw(500, 'q');
                std::stringstream in("\"" + raw + "\";");
                auto value = CText::readGeneric(in, {});
                LO6RS_TEST_CHECK(value.m_children.size() == 1 &&
                                 probe::owns(value.m_children[0].m_spelling.data()));
                LO6RS_TEST_CHECK(value.render() == "\"" + raw + "\"");
                auto copy = value;
                LO6RS_TEST_CHECK(copy == value &&
                                 probe::owns(copy.m_children[0].m_spelling.data()));
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "opaque_metadata") {
            auto before = probe::outstanding();
            {
                std::string key(300, 'K'), space(300, ' '), raw(400, 'x');
                std::string document = "{\"Text\" = \"\";\"PMR\" = \"\";\"Ordinary\" = \"\";" +
                                       space + "\"" + key + "\" = \"" + raw + "\";" + space + "}\n";
                std::stringstream in(document);
                CContext c;
                c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
                CTextObject o;
                read_object(in, o, format<CLegacyText>(), c);
                auto& g = *o.genericData();
                LO6RS_TEST_CHECK(probe::owns(g.m_properties[0].m_key.data()) &&
                                 probe::owns(g.m_properties[0].m_headerSpelling.data()) &&
                                 probe::owns(g.m_order.back().data()));
                auto& layout = g.m_layout->m_fields.at(memory::String(key));
                LO6RS_TEST_CHECK(probe::owns(layout.m_prefix.data()) &&
                                 probe::owns(layout.m_header.data()) &&
                                 probe::owns(g.m_layout->m_closing.data()));
                std::stringstream out;
                write_object(out, o, format<CLegacyText>());
                LO6RS_TEST_CHECK(out.str() == document);
                editor::CSession e(nullptr, nullptr, &format<CLegacyText>());
                e.select(o);
                e.eraseGeneric(key);
                LO6RS_TEST_CHECK(e.undo());
                std::stringstream restored;
                write_object(restored, o, format<CLegacyText>());
                LO6RS_TEST_CHECK(restored.str() == document);
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "pmr_sequence") {
            CDefaultGuard guard;
            CPmrSequence a;
            a.m_texts.emplace_back(300, 'a');
            a.m_texts.emplace_back(400, 'b');
            for (auto f_ptr : formats()) {
                std::stringstream in;
                write_object(in, a, *f_ptr);
                CPmrSequence b;
                read_object(in, b, *f_ptr);
                LO6RS_TEST_CHECK(b.m_texts == a.m_texts && probe::owns(b.m_texts.data()) &&
                                 probe::owns(b.m_texts[1].data()));
                LO6RS_TEST_CHECK(b.m_texts.get_allocator().resource() == memory::resource());
            }
            editor::CSession e;
            e.select(a);
            e.editElement("texts", 0, std::pmr::string(500, 'c', memory::resource()));
            LO6RS_TEST_CHECK(a.m_texts[0].size() == 500 && probe::owns(a.m_texts[0].data()));
            LO6RS_TEST_CHECK(e.undo() && a.m_texts[0].size() == 300);
            LO6RS_TEST_CHECK(e.redo() && a.m_texts[0].size() == 500);
            e.insertElement("texts", 1, std::pmr::string(600, 'd', memory::resource()));
            LO6RS_TEST_CHECK(a.m_texts.size() == 3 && a.m_texts[1].size() == 600 &&
                             probe::owns(a.m_texts[1].data()));
            LO6RS_TEST_CHECK(e.undo() && a.m_texts.size() == 2);
        } else if (test == "pmr_sequence_destination") {
            CDefaultGuard guard;
            std::pmr::monotonic_buffer_resource pool(memory::resource());
            using V = std::pmr::vector<std::pmr::string>;
            auto t_ptr =
                sequence_type<std::pmr::string, std::pmr::polymorphic_allocator<std::pmr::string>>(
                    value_type<std::pmr::string>());
            V a(memory::resource()), b(&pool);
            a.emplace_back(300, 'a');
            for (auto f_ptr : formats()) {
                std::stringstream in;
                t_ptr->write(in, &a, *f_ptr, {});
                t_ptr->read(in, &b, *f_ptr, {});
                LO6RS_TEST_CHECK(a == b && b.get_allocator().resource() == &pool &&
                                 b[0].get_allocator().resource() == &pool);
                std::stringstream direct;
                write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *f_ptr, direct, a, {});
                auto decoded =
                    read_dispatch<V>(static_cast<ConfiguredFormats*>(nullptr), *f_ptr, direct, {});
                LO6RS_TEST_CHECK(decoded == a &&
                                 decoded.get_allocator().resource() == memory::resource() &&
                                 probe::owns(decoded[0].data()));
            }
        } else if (test == "location") {
            auto* r_ptr = memory::resource();
            auto ptr = r_ptr->allocate(64, alignof(int));
            LO6RS_TEST_CHECK(probe::line() > 0 && std::string_view(probe::file()).size() > 0);
            r_ptr->deallocate(ptr, 64, alignof(int));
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
            LO6RS_TEST_CHECK(std::get<std::string>(session.get(id, "text")) == s &&
                             std::get<std::string>(session.get(id, "pmr")) == s);
            LO6RS_TEST_CHECK(probe::owns(a.m_text.data()) && probe::owns(a.m_pmr.data()));
        } else if (test == "localization") {
            auto before = probe::outstanding();
            {
                auto s = sample();
                localization::CLocalizedString key(s, s);
                LO6RS_TEST_CHECK(probe::owns(key.source().data()) &&
                                 probe::owns(key.context()->data()));
                auto copy = key;
                LO6RS_TEST_CHECK(copy == key && probe::owns(copy.source().data()) &&
                                 probe::owns(copy.context()->data()));
                localization::CLanguagePack pack;
                pack.add(key, s);
                LO6RS_TEST_CHECK(pack.translate(key) == s);
                for (auto f_ptr : formats()) {
                    std::stringstream out;
                    pack.write(out, *f_ptr);
                    localization::CLanguagePack next;
                    next.read(out, *f_ptr);
                    LO6RS_TEST_CHECK(next.translate(key) == s);
                }
            }
            LO6RS_TEST_CHECK(probe::outstanding() == before);
        } else if (test == "destination_resource") {
            std::pmr::monotonic_buffer_resource pool(memory::resource());
            CTextObject a;
            a.m_pmr.assign(300,
                           'a'); // direct descriptor read must preserve a caller-selected resource
            std::pmr::string target(100, 'b', &pool);
            auto t_ptr = value_type<std::pmr::string>();
            std::stringstream in;
            CCodec<std::pmr::string, CText>::write(in, a.m_pmr, {});
            t_ptr->read(in, &target, format<CText>(), {});
            LO6RS_TEST_CHECK(target == a.m_pmr && target.get_allocator().resource() == &pool);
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
