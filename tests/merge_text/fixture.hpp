#pragma once
// Hand-authored common documents and native type declarations.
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
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CLeaf : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
struct COther : CLeaf {
    std::string label = "a";
    LO6RS_DECLARE_CLASS(COther, CLeaf);
};
struct CUnknownLeaf : CLeaf {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnknownLeaf, CLeaf);
};
struct CRoot : CObject {
    std::vector<std::shared_ptr<CLeaf>> children;
    std::vector<std::optional<std::array<int, 2>>> values;
    LO6RS_DECLARE_CLASS(CRoot, CObject);
};
struct CEmbeddedRoot : CObject {
    CLeaf single;
    std::vector<std::optional<CLeaf>> nested;
    CLeaf omitted;
    LO6RS_DECLARE_CLASS(CEmbeddedRoot, CObject);
};
struct CBranch : CObject {
    std::shared_ptr<CLeaf> link;
    LO6RS_DECLARE_CLASS(CBranch, CObject);
};
struct CUnknownBranch : CBranch {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CUnknownBranch, CBranch);
};
struct CNarrowRoot : CObject {
    std::shared_ptr<CObject> broad_leaf, broad_branch;
    std::shared_ptr<CBranch> narrow_branch;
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
    auto a = std::make_shared<CLeaf>();
    auto b = std::make_shared<COther>();
    b->value = 2;
    root.children = {a, b, nullptr};
    root.values = {std::array<int, 2>{3, 4}, std::nullopt};
    return root;
}

inline const std::string expected = R"("Root" {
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
    auto missing = expected;
    missing.replace(missing.find("\"Other\""), 7, "\"Missing\"");
    return missing;
}
inline const std::string unknown_root = "\"Missing\" {\n    \"Value\" = 4;\n}\n";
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
void unknownClasses();
void narrowing();
void population();
void embedded_population(const std::string& known_forest, const CContext& known_recovery,
                         const TypePtr& floating);
void rejection_cases();
