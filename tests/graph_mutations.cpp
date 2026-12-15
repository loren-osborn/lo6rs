#include <lo6rs/lo6rs.hpp>
#include <iostream>
#include <random>
#include <unordered_set>

namespace lo6rs_test_graph_mutations {

using namespace lo6rs;
using namespace lo6rs::serialization;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
struct CTestNode : CObject {
    int m_number = 1;
    std::string m_label = "node";
    std::vector<CTestNode*> m_links;
    std::optional<std::vector<int>> m_values;
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node")
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROPERTY_NAMED(m_links, "links", "Links",
                     sequence_type<CTestNode*>(object_pointer_type<CTestNode>()));
LO6RS_PROPERTY_NAMED(m_values, "values", "Values",
                     optional_type(sequence_type<int>(integer_type<int>(0, 10))));
LO6RS_END_CLASS()
int run() {
    try {
        CTestNode a, b;
        a.m_links = {&b, &a, nullptr};
        b.m_links = {&a};
        a.m_values = std::vector<int>{1, 2, 3};
        b.m_label = "semi;\"\\\n";
        b.m_number = 7;
        CContext options;
        options.limits().m_maxCollection = 32;
        options.limits().m_maxDepth = 16;
        options.limits().m_maxString = 512;
        options.limits().m_maxGraphBytes = 8192;
        options.policy().m_allowGraphClass = [](const CClassInfo& cls) {
            return &cls == &CTestNode::GetStaticClassInfo();
        };
        std::mt19937 rng(0x10a55);
        std::size_t accepted = 0, rejected = 0;
        for (auto f_ptr : formats()) {
            std::ostringstream original;
            write_graph(original, a, *f_ptr, options);
            auto bytes = original.str();
            std::size_t local_accepted = 0, local_rejected = 0;
            for (int i = 0; i < 500; ++i) {
                std::string input = bytes;
                if (i) {
                    auto index = rng() % input.size();
                    switch (i % 5) {
                    case 0:
                        input.resize(index);
                        break;
                    case 1:
                        input[index] = static_cast<char>(rng() % 256);
                        break;
                    case 2:
                        input.erase(index, 1);
                        break;
                    case 3:
                        input.insert(index, 1, static_cast<char>(rng() % 256));
                        break;
                    default:
                        for (int j = 0; j < 3; ++j)
                            input[rng() % input.size()] = static_cast<char>(rng() % 256);
                        break;
                    }
                }
                std::optional<CObjectGraph> parsed;
                try {
                    std::istringstream stream(input);
                    parsed.emplace(read_graph(stream, *f_ptr, options));
                } catch (const std::exception&) {
                    ++local_rejected;
                    continue;
                }
                ++local_accepted;
                auto& graph = *parsed;
                LO6RS_TEST_CHECK(graph.size() > 0 &&
                                 graph.size() <= options.limits().m_maxCollection);
                std::unordered_set<const CObject*> identities;
                for (std::size_t j = 0; j < graph.size(); ++j)
                    identities.insert(&graph.at(j));
                for (std::size_t j = 0; j < graph.size(); ++j) {
                    auto& n = dynamic_cast<const CTestNode&>(graph.at(j));
                    LO6RS_TEST_CHECK(n.m_number >= 0 && n.m_number <= 100);
                    for (auto link_ptr : n.m_links)
                        LO6RS_TEST_CHECK(!link_ptr || identities.contains(link_ptr));
                    if (n.m_values)
                        for (auto v : *n.m_values)
                            LO6RS_TEST_CHECK(v >= 0 && v <= 10);
                }
                // A successful parse must produce a valid, canonical graph. Use a larger
                // output byte budget to allow normalized formatting to expand the input.
                auto output_options = options;
                output_options.limits().m_maxGraphBytes *= 2;
                std::stringstream normalized;
                write_graph(normalized, graph, *f_ptr, output_options);
                auto reconstructed = read_graph(normalized, *f_ptr, output_options);
                std::ostringstream again;
                write_graph(again, reconstructed, *f_ptr, output_options);
                LO6RS_TEST_CHECK(again.str() == normalized.str());
            }
            LO6RS_TEST_CHECK(local_accepted > 0 && local_rejected > 0);
            accepted += local_accepted;
            rejected += local_rejected;
        }
        std::cout << "graph mutations PASS: " << accepted << " accepted, " << rejected
                  << " rejected\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_graph_mutations

#undef LO6RS_TEST_CHECK

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_graph_mutations::run();
}
#endif
