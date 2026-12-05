#pragma once
// Shared schema declarations and exact-byte helpers; reflection definitions are in fixture.cpp.
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <sstream>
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
struct CBase : CObject {
    int number = 5;
    LO6RS_DECLARE_CLASS(CBase, CObject);
};
struct CEntry : CBase {
    static inline int getter_calls = 0;
    std::string name = "repeat";
    std::string future = "future-default";
    std::shared_ptr<CEntry> future_link;
    std::vector<std::string> words{"repeat", "", std::string("a\0b", 3)};
    CEntry* next = nullptr;
    LO6RS_DECLARE_CLASS(CEntry, CBase);
};
struct CTreeRoot : CObject {
    CEntry embedded;
    std::shared_ptr<CBase> child;
    std::shared_ptr<CBase> empty;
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
    CHECK(in.rdbuf()->sgetc() == EOF);
    return g;
}
inline CBinaryDocumentInfo inspect(const CCompiledBinaryFormat& f, const std::string& bytes,
                                  const CContext& c = {}) {
    std::istringstream in(bytes);
    auto info = f.inspect(in, c);
    CHECK(in.rdbuf()->sgetc() == EOF);
    return info;
}
inline void patch64(std::string& bytes, std::size_t pos, std::uint64_t value) {
    for (unsigned i = 0; i < 8; ++i)
        bytes.at(pos + i) = static_cast<char>(value >> (i * 8));
}
inline void check_graph(CObjectGraph& g, const CEntry& a, const CEntry& b) {
    auto& root = dynamic_cast<CEntry&>(g.root());
    CHECK(g.size() == 2 && root.next->next == &root && root.next->number == b.number);
    CHECK(root.name == a.name && root.words == a.words && root.number == a.number);
}

void graph_and_schema();
void independent_field_boundaries();
void composition();
void tree_and_errors();
void independent_header();
void recover_known_tree_fields();
void recover_known_graph_fields();
void recover_bounded_objects_and_forests();
void dynamicProperties();
