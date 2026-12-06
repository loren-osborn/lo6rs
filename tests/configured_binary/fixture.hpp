#pragma once
// Shared schema declarations and exact-byte helpers; reflection definitions are in fixture.cpp.
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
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
        } catch (const CError&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CBase : CObject {
    int m_number = 5;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CEntry : CBase {
    static inline int sm_getterCalls = 0;
    std::string m_name = "repeat";
    std::string m_future = "future-default";
    std::shared_ptr<CEntry> m_pFutureLink;
    std::vector<std::string> m_words{"repeat", "", std::string("a\0b", 3)};
    CEntry* m_pNext = nullptr;
    LO6RS_DECLARE_CLASS(CEntry, CBase);
};
struct CTreeRoot : CObject {
    CEntry m_embedded;
    std::shared_ptr<CBase> m_pChild;
    std::shared_ptr<CBase> m_pEmpty;
    LO6RS_DECLARE_CLASS(CTreeRoot, CObject);
};
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};
inline std::string graph_bytes(const CCompiledBinaryFormat& f, const CObject& root,
                               const CContext& c = {}) {
    std::ostringstream out;
    f.writeGraph(out, root, c);
    return out.str();
}
inline CObjectGraph load_graph(const CCompiledBinaryFormat& f, const std::string& bytes,
                               const CContext& c = {}) {
    std::istringstream in(bytes);
    auto g = f.readGraph(in, c);
    LO6RS_TEST_CHECK(in.rdbuf()->sgetc() == EOF);
    return g;
}
inline CBinaryDocumentInfo inspect(const CCompiledBinaryFormat& f, const std::string& bytes,
                                   const CContext& c = {}) {
    std::istringstream in(bytes);
    auto info = f.inspect(in, c);
    LO6RS_TEST_CHECK(in.rdbuf()->sgetc() == EOF);
    return info;
}
inline void patch64(std::string& bytes, std::size_t pos, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes.at(pos + i) = static_cast<char>(value >> (i * 8));
}
inline void check_graph(CObjectGraph& g, const CEntry& a, const CEntry& b) {
    auto& root = dynamic_cast<CEntry&>(g.root());
    LO6RS_TEST_CHECK(g.size() == 2 && root.m_pNext->m_pNext == &root &&
                     root.m_pNext->m_number == b.m_number);
    LO6RS_TEST_CHECK(root.m_name == a.m_name && root.m_words == a.m_words &&
                     root.m_number == a.m_number);
}

void graph_and_schema();
void independent_field_boundaries();
void composition();
void tree_and_errors();
void independent_header();
void recover_known_tree_fields();
void recover_known_graph_fields();
void recover_bounded_objects_and_forests();
void dynamic_properties();
