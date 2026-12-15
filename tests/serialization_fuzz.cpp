// Bounded deterministic mutation smoke test, and optional libFuzzer entrypoint.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <fstream>
#include <filesystem>
using namespace lo6rs;
using namespace lo6rs::serialization;
struct CFuzzNode : CObject {
    int m_value = 4;
    std::string m_label = "example";
    std::string m_future = "future label";
    std::uint8_t m_flags = 1;
    std::vector<int> m_items{1, 2, 3};
    std::weak_ptr<CFuzzNode> m_pLink;
    LO6RS_DECLARE_CLASS(CFuzzNode, CObject);
};
struct CFuzzRoot : CObject {
    std::vector<std::shared_ptr<CFuzzNode>> m_nodes;
    LO6RS_DECLARE_CLASS(CFuzzRoot, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFuzzNode, "FuzzNode", "Fuzz Node")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROPERTY_NAMED(
    m_flags, "flags", "Flags",
    bitfield_type<std::uint8_t>({{{"enabled"}, 0, 1, boolean_type(true)},
                                 {{"count"}, 1, 3, integer_type<unsigned>(0, 7)}}));
LO6RS_PROPERTY_NAMED(m_items, "items", "Items", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_pLink, "link", "Link", weak_object_type<CFuzzNode>());
LO6RS_PROFILE("old", "Old",
              {{"label", "Old Label"},
               {"value", "Old Value"},
               {"flags", "Flags"},
               {"items", "Items"},
               {"link", "Link"}});
LO6RS_PROFILE("future", "Future",
              {{"value", "Value"},
               {"label", "Label"},
               {"flags", "Flags"},
               {"items", "Items"},
               {"link", "Link"},
               CSerializedField::adapt<CFuzzNode, std::string>(
                   "Future Value", string_type(), [](const CFuzzNode& n) { return n.m_future; },
                   [](CFuzzNode& n, std::string v) { n.m_future = std::move(v); })});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuzzRoot, "FuzzRoot", "Fuzz Root")
LO6RS_PROPERTY_NAMED(m_nodes, "nodes", "Nodes",
                     sequence_type<std::shared_ptr<CFuzzNode>>(shared_object_type<CFuzzNode>()));
LO6RS_END_CLASS()
namespace {
constexpr unsigned TREE_MODE = 64u;
constexpr unsigned FOREST_MODE = 128u;
constexpr unsigned BINARY_RECOVERY_MODE = 16u | 32u;
CContext bounded() {
    CContext c;
    c.limits().m_maxString = 4096;
    c.limits().m_maxCollection = 128;
    c.limits().m_maxDepth = 16;
    c.limits().m_maxGraphBytes = 16384;
    c.limits().m_maxBlobBytes = 4096;
    c.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.policy().m_allowGraphClass = [](const CClassInfo& cl) {
        return &cl == &CFuzzNode::GetStaticClassInfo() || &cl == &CFuzzRoot::GetStaticClassInfo();
    };
    return c;
}
// First byte selects a format, reader (forest > tree > graph > direct), and
// options. No application-side effects, shared ownership
// cycles, external resources or arbitrary constructors are allowed in this fixture.
bool exercise(const std::uint8_t* data_ptr, std::size_t size, std::string* failure_ptr = nullptr) {
    if (!size || size > 16384)
        return false;
    auto fs = formats();
    const auto mode = data_ptr[0];
    const auto& f = *fs[((mode & 7) / 2) % fs.size()];
    std::istringstream in(std::string(reinterpret_cast<const char*>(data_ptr + 1), size - 1));
    auto c = bounded();
    // Exercise provisional inference, bounded witness generation and coordinated
    // promotion on mutated unknown fields as well as opaque capture.
    c.policy().m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
        static const auto integer_ptr = integer_type<std::int64_t>();
        static const auto floating_ptr = float_type<double>();
        static const auto string_ptr = string_type();
        static const auto sequence_ptr = sequence_type<double>(floating_ptr);
        return memory::Vector<TypePtr>{integer_ptr, floating_ptr, string_ptr, sequence_ptr};
    };
    c.policy().m_bPromoteUnknownProperties = true;
    if (mode & 8)
        c.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
    if (mode & 16)
        c.select(CFuzzNode::GetStaticClassInfo(), "old");
    if (mode & 32) {
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.policy().m_allowUnknownGraphClass = [](std::string_view, const CClassInfo& base) {
            return &base == &CFuzzNode::GetStaticClassInfo();
        };
    }
    try {
        // Selector 6/7 is the new self-describing Binary, not packed Binary.
        // Its complete bounded document, schema inspection and known-class
        // opaque recovery are separate entry points.
        if ((mode & 6) == 6) {
            c.policy().m_unknownClasses = UnknownClassPolicy::REJECT;
            c.policy().m_unknownFields = UnknownFieldPolicy::REJECT;
            c.policy().m_bPromoteUnknownProperties = false;
            if ((mode & BINARY_RECOVERY_MODE) == BINARY_RECOVERY_MODE) {
                c.knowledge().m_profiles.clear();
                const auto& binary = default_stream_binary();
                if (mode & FOREST_MODE)
                    (void)binary.readTreeSectionPermissive<CFuzzNode, CFuzzRoot>(in, size - 1, c);
                else if (mode & TREE_MODE)
                    (void)binary.readTreePermissive<CFuzzNode, CFuzzRoot>(in, c);
                else if (mode & 1)
                    (void)binary.readGraphPermissive<CFuzzNode, CFuzzRoot>(in, c);
                else {
                    CFuzzNode node;
                    binary.readObjectPermissive<CFuzzNode>(in, size - 1, node, c);
                }
            } else if (mode & 32) {
                (void)default_binary_format().inspect(in, c);
            } else if (mode & FOREST_MODE) {
                (void)default_stream_binary().readTreeSectionStrict(in, size - 1, c);
            } else if (mode & TREE_MODE) {
                (void)default_stream_binary().readTreeStrict(in, c);
            } else if (mode & 1) {
                (void)default_stream_binary().readGraphStrict(in, c);
            } else {
                CFuzzNode node;
                default_stream_binary().readObjectStrict(in, size - 1, node, c);
            }
            return true;
        }
        if (mode & FOREST_MODE) {
            auto roots = read_tree_section(in, size - 1, f, c);
            (void)roots;
        } else if (mode & TREE_MODE) {
            auto root_ptr = read_tree(in, f, c);
            (void)root_ptr;
        } else if (mode & 1) {
            auto g = read_graph(in, f, c);
            (void)g.root();
        } else {
            CFuzzNode node;
            read_object(in, node, f, c);
        }
        return true;
    } catch (const std::exception& e) {
        if (failure_ptr)
            *failure_ptr = e.what();
        return false;
    }
}
std::vector<std::string> seeds(std::vector<std::string>& conflicting,
                               std::vector<std::string>& truncated_forests) {
    std::vector<std::string> result;
    unsigned mode = 0;
    for (auto f_ptr : formats()) {
        CFuzzNode node;
        std::ostringstream tree;
        write_object(tree, node, *f_ptr, bounded());
        result.push_back(std::string(1, char(mode)) + tree.str());
        if (f_ptr->m_bHumanReadable) {
            auto recovered = tree.str();
            auto closing = recovered.rfind('}');
            if (closing == std::string::npos)
                throw std::runtime_error("no object closing delimiter in text corpus");
            auto collection_ptr = f_ptr->m_pSequenceHasItem ? "[1.25;0.1;]" : "[2;1.25;0.1;]";
            recovered.insert(closing, std::string("\n\"Future Integer\" = 9007199254740993;\n") +
                                          "\"Future Fraction\" = 0.10000000000000001;\n" +
                                          "\"Future Collection\" = " + collection_ptr + ";\n" +
                                          "\"Future Zero\" = -0.00e+12;\n");
            result.push_back(std::string(1, char(mode)) + recovered);
        }
        auto old = bounded();
        old.select(CFuzzNode::GetStaticClassInfo(), "old");
        std::ostringstream legacy;
        write_object(legacy, node, *f_ptr, old);
        result.push_back(std::string(1, char(mode | 16)) + legacy.str());
        CFuzzRoot root;
        auto a_ptr = memory::make_shared<CFuzzNode>();
        auto b_ptr = memory::make_shared<CFuzzNode>();
        a_ptr->m_pLink = b_ptr;
        b_ptr->m_pLink = a_ptr;
        root.m_nodes = {a_ptr, b_ptr, a_ptr};
        for (unsigned addressed : {0u, 8u}) {
            auto c = bounded();
            if (addressed)
                c.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
            std::ostringstream graph;
            write_graph(graph, root, *f_ptr, c);
            result.push_back(std::string(1, char(mode | 1 | addressed)) + graph.str());
            if (f_ptr->m_bHumanReadable) {
                auto future = graph.str();
                auto pos = future.find("\"Fuzz Node\"");
                if (pos == std::string::npos)
                    throw std::runtime_error("no class name in graph");
                auto selector = std::string(1, char(mode | 1 | addressed | 32));
                if (f_ptr->m_pInlineGraph) {
                    // Every reference to the same identity carries its class label.
                    // Retain the old, definition-only rename as a rejection fixture.
                    auto inconsistent = future;
                    inconsistent.replace(pos + 1, 9, "Future Node");
                    conflicting.push_back(selector + inconsistent);

                    // Rename only the first node, including its weak and shared
                    // aliases. The second node must remain a known Fuzz Node.
                    std::istringstream reference(future.substr(pos));
                    auto ref = f_ptr->m_pInlineGraph->m_pReadReference(reference, c);
                    std::ostringstream before, after;
                    f_ptr->m_pInlineGraph->m_pWriteReference(before, ref, c);
                    ref.m_name = "Future Node";
                    f_ptr->m_pInlineGraph->m_pWriteReference(after, ref, c);
                    const auto old_token = before.str(), new_token = after.str();
                    std::size_t replaced = 0;
                    for (; (pos = future.find(old_token, pos)) != std::string::npos;
                         pos += new_token.size()) {
                        future.replace(pos, old_token.size(), new_token);
                        ++replaced;
                    }
                    if (replaced != 3)
                        throw std::runtime_error("unexpected graph alias count in corpus");
                } else {
                    future.replace(pos + 1, 9, "Future Node");
                }
                result.push_back(selector + future);
            }
        }
        // Owning trees use distinct children and no borrowed relationships.
        a_ptr->m_pLink.reset();
        b_ptr->m_pLink.reset();
        root.m_nodes = {a_ptr, b_ptr};
        std::ostringstream owning;
        write_tree(owning, root, *f_ptr, bounded());
        result.push_back(std::string(1, char(mode | TREE_MODE)) + owning.str());
        const std::array<const CObject*, 2> roots{&root, &node};
        auto forest = encode_tree_section(roots, *f_ptr, bounded());
        result.push_back(std::string(1, char(mode | FOREST_MODE)) + forest);
        std::ostringstream second;
        write_tree(second, node, *f_ptr, bounded());
        const auto second_root = second.str();
        // A forest may have a valid prefix, but a partial second root must fail.
        truncated_forests.push_back(std::string(1, char(mode | FOREST_MODE)) + owning.str() +
                                    second_root.substr(0, second_root.size() / 2));
        if (f_ptr->m_bHumanReadable) {
            auto future = owning.str();
            auto pos = future.find("\"Fuzz Node\"");
            if (pos == std::string::npos)
                throw std::runtime_error("no child class name in tree");
            future.replace(pos + 1, 9, "Future Node");
            result.push_back(std::string(1, char(mode | TREE_MODE | 32)) + future);
            // A known second root plus an unresolved child in the first root.
            result.push_back(std::string(1, char(mode | FOREST_MODE | 32)) + future + second_root);
            truncated_forests.push_back(std::string(1, char(mode | FOREST_MODE | 32)) + future +
                                        second_root.substr(0, second_root.size() / 2));
        }
        mode += 2;
    }
    // Exercise the actual candidate default using the same mutations as all
    // existing codecs. Include its recursive schema and string directory.
    {
        const auto& f = default_stream_binary();
        constexpr unsigned SELECTOR = 6;
        auto c = bounded();
        c.policy().m_unknownFields = UnknownFieldPolicy::REJECT;
        CFuzzNode node;
        result.push_back(std::string(1, char(SELECTOR)) + f.encodeObject(node, c));
        auto old = c;
        old.select(CFuzzNode::GetStaticClassInfo(), "old");
        result.push_back(std::string(1, char(SELECTOR | 16)) + f.encodeObject(node, old));
        CFuzzRoot root;
        auto a_ptr = memory::make_shared<CFuzzNode>(), b_ptr = memory::make_shared<CFuzzNode>();
        a_ptr->m_pLink = b_ptr;
        b_ptr->m_pLink = a_ptr;
        root.m_nodes = {a_ptr, b_ptr, a_ptr};
        for (unsigned addressed : {0u, 8u}) {
            auto options = c;
            if (addressed)
                options.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
            std::ostringstream out;
            f.writeGraph(out, root, options);
            result.push_back(std::string(1, char(SELECTOR | 1 | addressed)) + out.str());
        }
        a_ptr->m_pLink.reset();
        b_ptr->m_pLink.reset();
        root.m_nodes = {a_ptr, b_ptr};
        std::ostringstream tree;
        f.writeTree(tree, root, c);
        result.push_back(std::string(1, char(SELECTOR | TREE_MODE)) + tree.str());
        const std::array<const CObject*, 2> roots{&root, &node};
        auto forest = f.encodeTreeSection(roots, c);
        result.push_back(std::string(1, char(SELECTOR | FOREST_MODE)) + forest);
        truncated_forests.push_back(std::string(1, char(SELECTOR | FOREST_MODE)) +
                                    forest.substr(0, forest.size() - 1));
        result.push_back(std::string(1, char(SELECTOR | 32)) + tree.str());
        auto future = c;
        future.select(CFuzzNode::GetStaticClassInfo(), "future");
        constexpr unsigned RECOVER = SELECTOR | BINARY_RECOVERY_MODE;
        result.push_back(std::string(1, char(RECOVER)) + f.encodeObject(node, future));
        std::ostringstream future_tree;
        f.writeTree(future_tree, root, future);
        result.push_back(std::string(1, char(RECOVER | TREE_MODE)) + future_tree.str());
        auto future_forest = f.encodeTreeSection(roots, future);
        result.push_back(std::string(1, char(RECOVER | FOREST_MODE)) + future_forest);
        truncated_forests.push_back(std::string(1, char(RECOVER | FOREST_MODE)) +
                                    future_forest.substr(0, future_forest.size() - 1));
        a_ptr->m_pLink = b_ptr;
        b_ptr->m_pLink = a_ptr;
        for (auto identity :
             {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
            future.identityEncoding() = identity;
            std::ostringstream future_graph;
            f.writeGraph(future_graph, root, future);
            result.push_back(
                std::string(1, char(RECOVER | 1 |
                                    (identity == ObjectIdentityEncoding::ADDRESS32 ? 8 : 0))) +
                future_graph.str());
        }
    }
    return result;
}
} // namespace
#ifdef LO6RS_LIBFUZZER
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    (void)exercise(data, size);
    return 0;
}
#else
int main(int argc, char** argv_ptr) try {
    std::vector<std::string> conflicting, truncated_forests;
    auto corpus = seeds(conflicting, truncated_forests);
    if (argc == 2) {
        std::filesystem::create_directories(argv_ptr[1]);
        for (std::size_t i = 0; i < corpus.size(); ++i) {
            std::ofstream out(std::filesystem::path(argv_ptr[1]) / std::to_string(i),
                              std::ios::binary);
            out.write(corpus[i].data(), static_cast<std::streamsize>(corpus[i].size()));
            if (!out)
                throw std::runtime_error("corpus write failed");
        }
    } else if (argc != 1)
        throw std::invalid_argument("optional corpus directory only");
    std::size_t accepted = 0, rejected = 0;
    auto check = [&](const std::string& bytes, std::string* failure_ptr = nullptr) {
        bool ok = exercise(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size(),
                           failure_ptr);
        (ok ? accepted : rejected)++;
        return ok;
    };
    std::uint32_t rng = 0x12345678u;
    auto next = [&] {
        rng ^= rng << 13;
        rng ^= rng >> 17;
        rng ^= rng << 5;
        return rng;
    };
    for (const auto& original : conflicting) {
        std::string failure;
        if (check(original, &failure) || failure != "conflicting class labels for graph identity")
            throw std::runtime_error("inconsistent graph class labels not rejected: " + failure);
    }
    for (const auto& truncated : truncated_forests) {
        if (check(truncated))
            throw std::runtime_error("partial second tree accepted in bounded forest");
    }
    for (std::size_t index = 0; index < corpus.size(); ++index) {
        const auto& original = corpus[index];
        std::string failure;
        if (!check(original, &failure))
            throw std::runtime_error(
                "valid corpus rejected at seed " + std::to_string(index) + " (mode " +
                std::to_string(static_cast<unsigned char>(original[0])) + "): " + failure);
        if ((original[0] & 32) && (original[0] & 6) != 6) {
            auto strict = original;
            strict[0] &= ~32;
            if (check(strict))
                throw std::runtime_error("unknown class corpus accepted in strict mode");
        }
        if ((original[0] & 6) == 6 &&
            (original[0] & BINARY_RECOVERY_MODE) == BINARY_RECOVERY_MODE) {
            auto strict = original;
            strict[0] &= ~BINARY_RECOVERY_MODE;
            if (check(strict))
                throw std::runtime_error("unknown Binary field corpus accepted in strict mode");
        }
        for (std::size_t n = 1; n < original.size(); ++n)
            check(original.substr(0, n));
        for (int i = 0; i < 512; ++i) {
            auto bytes = original;
            auto pos = 1 + next() % (bytes.size() - 1);
            switch (next() % 4) {
            case 0:
                bytes[pos] ^= char(1u << (next() % 8));
                break;
            case 1:
                bytes.erase(pos, 1);
                break;
            case 2:
                bytes.insert(pos, 1, char(next()));
                break;
            case 3:
                bytes[pos] = char(next());
                break;
            }
            check(bytes);
        }
    }
    if (!rejected)
        throw std::runtime_error("mutation rejection never exercised");
    std::cout << "serialization mutation smoke: " << accepted << " accepted, " << rejected
              << " rejected\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << '\n';
    return 1;
}
#endif
