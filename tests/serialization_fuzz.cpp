// Bounded deterministic mutation smoke test, and optional libFuzzer entrypoint.
#include <lo6rs/lo6rs.hpp>
#include <lo6rs/configured_stream.hpp>
#include <iostream>
#include <fstream>
#include <filesystem>
using namespace lo6rs;
using namespace lo6rs::serialization;
struct CFuzzNode : CObject {
    int value = 4;
    std::string label = "example";
    std::string future = "future label";
    std::uint8_t flags = 1;
    std::vector<int> items{1, 2, 3};
    std::weak_ptr<CFuzzNode> link;
    LO6RS_DECLARE_CLASS(CFuzzNode, CObject);
};
struct CFuzzRoot : CObject {
    std::vector<std::shared_ptr<CFuzzNode>> nodes;
    LO6RS_DECLARE_CLASS(CFuzzRoot, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFuzzNode, "FuzzNode", "Fuzz Node")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 100));
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROPERTY(flags, "Flags",
               bitfield_type<std::uint8_t>({{{"enabled"}, 0, 1, boolean_type(true)},
                                            {{"count"}, 1, 3, integer_type<unsigned>(0, 7)}}));
LO6RS_PROPERTY(items, "Items", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY(link, "Link", weak_object_type<CFuzzNode>());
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
                   "Future Value", string_type(), [](const CFuzzNode& n) { return n.future; },
                   [](CFuzzNode& n, std::string v) { n.future = std::move(v); })});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuzzRoot, "FuzzRoot", "Fuzz Root")
LO6RS_PROPERTY(nodes, "Nodes",
               sequence_type<std::shared_ptr<CFuzzNode>>(shared_object_type<CFuzzNode>()));
LO6RS_END_CLASS()
namespace {
constexpr unsigned tree_mode = 64u;
constexpr unsigned forest_mode = 128u;
constexpr unsigned binary_recovery_mode = 16u | 32u;
CContext bounded() {
    CContext c;
    c.m_maxString = 4096;
    c.m_maxCollection = 128;
    c.m_maxDepth = 16;
    c.m_maxGraphBytes = 16384;
    c.m_maxBlobBytes = 4096;
    c.m_unknownFields = UnknownFieldPolicy::PRESERVE;
    c.m_allowGraphClass = [](const CClassInfo& cl) {
        return &cl == &CFuzzNode::staticClassInfo() || &cl == &CFuzzRoot::staticClassInfo();
    };
    return c;
}
// First byte selects a format, reader (forest > tree > graph > direct), and
// options. No application-side effects, shared ownership
// cycles, external resources or arbitrary constructors are allowed in this fixture.
bool exercise(const std::uint8_t* data, std::size_t size, std::string* failure = nullptr) {
    if (!size || size > 16384)
        return false;
    auto fs = formats();
    const auto mode = data[0];
    const auto& f = *fs[((mode & 7) / 2) % fs.size()];
    std::istringstream in(std::string(reinterpret_cast<const char*>(data + 1), size - 1));
    auto c = bounded();
    // Exercise provisional inference, bounded witness generation and coordinated
    // promotion on mutated unknown fields as well as opaque capture.
    c.m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
        static const auto integer = integer_type<std::int64_t>();
        static const auto floating = float_type<double>();
        static const auto string = string_type();
        static const auto sequence = sequence_type<double>(floating);
        return memory::Vector<TypePtr>{integer, floating, string, sequence};
    };
    c.m_bPromoteUnknownProperties = true;
    if (mode & 8)
        c.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
    if (mode & 16)
        c.select(CFuzzNode::staticClassInfo(), "old");
    if (mode & 32) {
        c.m_unknownClasses = UnknownClassPolicy::PRESERVE;
        c.m_allowUnknownGraphClass = [](std::string_view, const CClassInfo& base) {
            return &base == &CFuzzNode::staticClassInfo();
        };
    }
    try {
        // Selector 6/7 is the new self-describing Binary, not packed Binary.
        // Its complete bounded document, schema inspection and known-class
        // opaque recovery are separate entry points.
        if ((mode & 6) == 6) {
            c.m_unknownClasses = UnknownClassPolicy::REJECT;
            c.m_unknownFields = UnknownFieldPolicy::REJECT;
            c.m_bPromoteUnknownProperties = false;
            if ((mode & binary_recovery_mode) == binary_recovery_mode) {
                c.m_profiles.clear();
                const auto& binary = default_stream_binary();
                if (mode & forest_mode)
                    (void)binary.readTreeSectionPermissive<CFuzzNode, CFuzzRoot>(in, size - 1, c);
                else if (mode & tree_mode)
                    (void)binary.readTreePermissive<CFuzzNode, CFuzzRoot>(in, c);
                else if (mode & 1)
                    (void)binary.readGraphPermissive<CFuzzNode, CFuzzRoot>(in, c);
                else {
                    CFuzzNode node;
                    binary.readObjectPermissive<CFuzzNode>(in, size - 1, node, c);
                }
            } else if (mode & 32) {
                (void)default_binary_format().inspect(in, c);
            } else if (mode & forest_mode) {
                (void)default_stream_binary().readTreeSectionStrict(in, size - 1, c);
            } else if (mode & tree_mode) {
                (void)default_stream_binary().readTreeStrict(in, c);
            } else if (mode & 1) {
                (void)default_stream_binary().readGraphStrict(in, c);
            } else {
                CFuzzNode node;
                default_stream_binary().readObjectStrict(in, size - 1, node, c);
            }
            return true;
        }
        if (mode & forest_mode) {
            auto roots = read_tree_section(in, size - 1, f, c);
            (void)roots;
        } else if (mode & tree_mode) {
            auto root = read_tree(in, f, c);
            (void)root;
        } else if (mode & 1) {
            auto g = read_graph(in, f, c);
            (void)g.root();
        } else {
            CFuzzNode node;
            read_object(in, node, f, c);
        }
        return true;
    } catch (const std::exception& e) {
        if (failure)
            *failure = e.what();
        return false;
    }
}
std::vector<std::string> seeds(std::vector<std::string>& conflicting,
                               std::vector<std::string>& truncated_forests) {
    std::vector<std::string> result;
    unsigned mode = 0;
    for (auto f : formats()) {
        CFuzzNode node;
        std::ostringstream tree;
        write_object(tree, node, *f, bounded());
        result.push_back(std::string(1, char(mode)) + tree.str());
        if (f->m_bHumanReadable) {
            auto recovered = tree.str();
            auto closing = recovered.rfind('}');
            if (closing == std::string::npos)
                throw std::runtime_error("no object closing delimiter in text corpus");
            auto collection = f->m_pSequenceHasItem ? "[1.25;0.1;]" : "[2;1.25;0.1;]";
            recovered.insert(closing, std::string("\n\"Future Integer\" = 9007199254740993;\n") +
                                          "\"Future Fraction\" = 0.10000000000000001;\n" +
                                          "\"Future Collection\" = " + collection + ";\n" +
                                          "\"Future Zero\" = -0.00e+12;\n");
            result.push_back(std::string(1, char(mode)) + recovered);
        }
        auto old = bounded();
        old.select(CFuzzNode::staticClassInfo(), "old");
        std::ostringstream legacy;
        write_object(legacy, node, *f, old);
        result.push_back(std::string(1, char(mode | 16)) + legacy.str());
        CFuzzRoot root;
        auto a = memory::make_shared<CFuzzNode>();
        auto b = memory::make_shared<CFuzzNode>();
        a->link = b;
        b->link = a;
        root.nodes = {a, b, a};
        for (unsigned addressed : {0u, 8u}) {
            auto c = bounded();
            if (addressed)
                c.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
            std::ostringstream graph;
            write_graph(graph, root, *f, c);
            result.push_back(std::string(1, char(mode | 1 | addressed)) + graph.str());
            if (f->m_bHumanReadable) {
                auto future = graph.str();
                auto pos = future.find("\"Fuzz Node\"");
                if (pos == std::string::npos)
                    throw std::runtime_error("no class name in graph");
                auto selector = std::string(1, char(mode | 1 | addressed | 32));
                if (f->m_pInlineGraph) {
                    // Every reference to the same identity carries its class label.
                    // Retain the old, definition-only rename as a rejection fixture.
                    auto inconsistent = future;
                    inconsistent.replace(pos + 1, 9, "Future Node");
                    conflicting.push_back(selector + inconsistent);

                    // Rename only the first node, including its weak and shared
                    // aliases. The second node must remain a known Fuzz Node.
                    std::istringstream reference(future.substr(pos));
                    auto ref = f->m_pInlineGraph->m_pReadReference(reference, c);
                    std::ostringstream before, after;
                    f->m_pInlineGraph->m_pWriteReference(before, ref, c);
                    ref.m_name = "Future Node";
                    f->m_pInlineGraph->m_pWriteReference(after, ref, c);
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
        a->link.reset();
        b->link.reset();
        root.nodes = {a, b};
        std::ostringstream owning;
        write_tree(owning, root, *f, bounded());
        result.push_back(std::string(1, char(mode | tree_mode)) + owning.str());
        const std::array<const CObject*, 2> roots{&root, &node};
        auto forest = encode_tree_section(roots, *f, bounded());
        result.push_back(std::string(1, char(mode | forest_mode)) + forest);
        std::ostringstream second;
        write_tree(second, node, *f, bounded());
        const auto second_root = second.str();
        // A forest may have a valid prefix, but a partial second root must fail.
        truncated_forests.push_back(std::string(1, char(mode | forest_mode)) + owning.str() +
                                    second_root.substr(0, second_root.size() / 2));
        if (f->m_bHumanReadable) {
            auto future = owning.str();
            auto pos = future.find("\"Fuzz Node\"");
            if (pos == std::string::npos)
                throw std::runtime_error("no child class name in tree");
            future.replace(pos + 1, 9, "Future Node");
            result.push_back(std::string(1, char(mode | tree_mode | 32)) + future);
            // A known second root plus an unresolved child in the first root.
            result.push_back(std::string(1, char(mode | forest_mode | 32)) + future + second_root);
            truncated_forests.push_back(std::string(1, char(mode | forest_mode | 32)) + future +
                                        second_root.substr(0, second_root.size() / 2));
        }
        mode += 2;
    }
    // Exercise the actual candidate default using the same mutations as all
    // existing codecs. Include its recursive schema and string directory.
    {
        const auto& f = default_stream_binary();
        constexpr unsigned selector = 6;
        auto c = bounded();
        c.m_unknownFields = UnknownFieldPolicy::REJECT;
        CFuzzNode node;
        result.push_back(std::string(1, char(selector)) + f.encodeObject(node, c));
        auto old = c;
        old.select(CFuzzNode::staticClassInfo(), "old");
        result.push_back(std::string(1, char(selector | 16)) + f.encodeObject(node, old));
        CFuzzRoot root;
        auto a = memory::make_shared<CFuzzNode>(), b = memory::make_shared<CFuzzNode>();
        a->link = b;
        b->link = a;
        root.nodes = {a, b, a};
        for (unsigned addressed : {0u, 8u}) {
            auto options = c;
            if (addressed)
                options.m_objectIdentity = ObjectIdentityEncoding::ADDRESS32;
            std::ostringstream out;
            f.writeGraph(out, root, options);
            result.push_back(std::string(1, char(selector | 1 | addressed)) + out.str());
        }
        a->link.reset();
        b->link.reset();
        root.nodes = {a, b};
        std::ostringstream tree;
        f.writeTree(tree, root, c);
        result.push_back(std::string(1, char(selector | tree_mode)) + tree.str());
        const std::array<const CObject*, 2> roots{&root, &node};
        auto forest = f.encodeTreeSection(roots, c);
        result.push_back(std::string(1, char(selector | forest_mode)) + forest);
        truncated_forests.push_back(std::string(1, char(selector | forest_mode)) +
                                    forest.substr(0, forest.size() - 1));
        result.push_back(std::string(1, char(selector | 32)) + tree.str());
        auto future = c;
        future.select(CFuzzNode::staticClassInfo(), "future");
        constexpr unsigned recover = selector | binary_recovery_mode;
        result.push_back(std::string(1, char(recover)) + f.encodeObject(node, future));
        std::ostringstream future_tree;
        f.writeTree(future_tree, root, future);
        result.push_back(std::string(1, char(recover | tree_mode)) + future_tree.str());
        auto future_forest = f.encodeTreeSection(roots, future);
        result.push_back(std::string(1, char(recover | forest_mode)) + future_forest);
        truncated_forests.push_back(std::string(1, char(recover | forest_mode)) +
                                    future_forest.substr(0, future_forest.size() - 1));
        a->link = b;
        b->link = a;
        for (auto identity :
             {ObjectIdentityEncoding::SEQUENTIAL, ObjectIdentityEncoding::ADDRESS32}) {
            future.m_objectIdentity = identity;
            std::ostringstream future_graph;
            f.writeGraph(future_graph, root, future);
            result.push_back(
                std::string(1, char(recover | 1 |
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
int main(int argc, char** argv) try {
    std::vector<std::string> conflicting, truncated_forests;
    auto corpus = seeds(conflicting, truncated_forests);
    if (argc == 2) {
        std::filesystem::create_directories(argv[1]);
        for (std::size_t i = 0; i < corpus.size(); ++i) {
            std::ofstream out(std::filesystem::path(argv[1]) / std::to_string(i), std::ios::binary);
            out.write(corpus[i].data(), static_cast<std::streamsize>(corpus[i].size()));
            if (!out)
                throw std::runtime_error("corpus write failed");
        }
    } else if (argc != 1)
        throw std::invalid_argument("optional corpus directory only");
    std::size_t accepted = 0, rejected = 0;
    auto check = [&](const std::string& bytes, std::string* failure = nullptr) {
        bool ok =
            exercise(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size(), failure);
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
            (original[0] & binary_recovery_mode) == binary_recovery_mode) {
            auto strict = original;
            strict[0] &= ~binary_recovery_mode;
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
