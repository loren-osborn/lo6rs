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
struct Leaf : CObject {
    int value = 1;
    LO6RS_DECLARE_CLASS(Leaf, CObject);
};
struct Other : Leaf {
    std::string label = "a";
    LO6RS_DECLARE_CLASS(Other, Leaf);
};
struct UnknownLeaf : Leaf {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(UnknownLeaf, Leaf);
};
struct Root : CObject {
    std::vector<std::shared_ptr<Leaf>> children;
    std::vector<std::optional<std::array<int, 2>>> values;
    LO6RS_DECLARE_CLASS(Root, CObject);
};
struct EmbeddedRoot : CObject {
    Leaf single;
    std::vector<std::optional<Leaf>> nested;
    Leaf omitted;
    LO6RS_DECLARE_CLASS(EmbeddedRoot, CObject);
};
struct Branch : CObject {
    std::shared_ptr<Leaf> link;
    LO6RS_DECLARE_CLASS(Branch, CObject);
};
struct UnknownBranch : Branch {
    LO6RS_DECLARE_CLASS_NO_BRIDGES(UnknownBranch, Branch);
};
struct NarrowRoot : CObject {
    std::shared_ptr<CObject> broad_leaf, broad_branch;
    std::shared_ptr<Branch> narrow_branch;
    LO6RS_DECLARE_CLASS(NarrowRoot, CObject);
};
class Nonseekable : public std::streambuf {
    std::string m_bytes;

public:
    explicit Nonseekable(std::string bytes) : m_bytes(std::move(bytes)) {
        setg(m_bytes.data(), m_bytes.data(), m_bytes.data() + m_bytes.size());
    }
};

inline Root make_root() {
    Root root;
    auto a = std::make_shared<Leaf>();
    auto b = std::make_shared<Other>();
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
