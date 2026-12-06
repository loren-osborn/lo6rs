#pragma once
// Hand-authored common documents and native type declarations.
#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                                             \
    } while (false)
struct CLeaf : CObject {
    int m_value = 1;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
struct COther : CLeaf {
    std::string m_label = "a";
    LO6RS_DECLARE_CLASS(COther, CLeaf);
};
struct CUnknownLeaf : CLeaf {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnknownLeaf, CLeaf);
};
struct CRoot : CObject {
    std::vector<std::shared_ptr<CLeaf>> m_children;
    std::vector<std::optional<std::array<int, 2>>> m_values;
    LO6RS_DECLARE_CLASS(CRoot, CObject);
};
struct CEmbeddedRoot : CObject {
    CLeaf m_single;
    std::vector<std::optional<CLeaf>> m_nested;
    CLeaf m_omitted;
    LO6RS_DECLARE_CLASS(CEmbeddedRoot, CObject);
};
struct CBranch : CObject {
    std::shared_ptr<CLeaf> m_pLink;
    LO6RS_DECLARE_CLASS(CBranch, CObject);
};
struct CUnknownBranch : CBranch {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnknownBranch, CBranch);
};
struct CNarrowRoot : CObject {
    std::shared_ptr<CObject> m_pBroadLeaf, m_pBroadBranch;
    std::shared_ptr<CBranch> m_pNarrowBranch;
    LO6RS_DECLARE_CLASS(CNarrowRoot, CObject);
};
class CNonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit CNonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};

inline CRoot make_root() {
    CRoot root;
    auto a_ptr = std::make_shared<CLeaf>();
    auto b_ptr = std::make_shared<COther>();
    b_ptr->m_value = 2;
    root.m_children = {a_ptr, b_ptr, nullptr};
    root.m_values = {std::array<int, 2>{3, 4}, std::nullopt};
    return root;
}

inline const std::string EXPECTED = R"("Root" {
    "Children" = [
        "Leaf" {
            "Value" = 1;
        };
        "Other" {
            "Value" = 2;
            "Label" = "a";
        };
        "";
    ];
    "Values" = [
        [
            [
                3;
                4;
            ];
        ];
        [];
    ];
}
)";
inline std::string missing_document() {
    auto missing = EXPECTED;
    missing.replace(missing.find("\"Other\""), 7, "\"Missing\"");
    return missing;
}
inline const std::string UNKNOWN_ROOT = "\"Missing\" {\n    \"Value\" = 4;\n}\n";
inline std::shared_ptr<CObject> read(std::string text, CContext c = {}) {
    std::istringstream s(std::move(text));
    return read_tree(s, format<MergeText>(), c);
}
inline CContext preserve_classes() {
    CContext c;
    c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
    return c;
}
void roundtrip();
void opaque_layout();
void independent_edits();
void unknown_classes();
void narrowing();
void population();
void embedded_population(const std::string& known_forest, const CContext& known_recovery,
                         const TypePtr& floating);
void rejection_cases();
