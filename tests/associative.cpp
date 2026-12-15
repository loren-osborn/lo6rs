#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_associative {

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
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
using Scores = std::map<std::string, int>;
using HashScores = std::unordered_map<std::string, int>;
struct CLeaf : CObject {
    int m_n = 0;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CLeaf, CUnknownLeaf, "UnknownLeaf", "Unknown Leaf")
LO6RS_BEGIN_CLASS_NAMED(CLeaf, "Leaf", "Leaf")
LO6RS_PROPERTY_NAMED(m_n, "n", "N", integer_type<int>());
LO6RS_END_CLASS()
using Children = std::map<std::string, std::shared_ptr<CLeaf>>;
using Embedded = std::map<int, CLeaf>;
struct CHolder : CObject {
    Scores m_ordered;
    HashScores m_hashed;
    std::shared_ptr<CObject> m_pBroad;
    Children m_children;
    Embedded m_embedded;
    LO6RS_DECLARE_CLASS(CHolder, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CHolder, "Holder", "Holder")
LO6RS_PROPERTY_NAMED(m_ordered, "ordered", "Ordered",
                     map_type<std::string, int>(string_type(), integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_hashed, "hashed", "Hashed",
                     unordered_map_type<std::string, int>(string_type(), integer_type<int>(0, 10)));
LO6RS_PROPERTY_NAMED(m_pBroad, "broad", "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     map_type<std::string, std::shared_ptr<CLeaf>>(string_type(),
                                                                   shared_object_type<CLeaf>()));
LO6RS_PROPERTY_NAMED(m_embedded, "embedded", "Embedded",
                     map_type<int, CLeaf>(integer_type<int>(), object_type<CLeaf>()));
LO6RS_END_CLASS()
int run() {
    try {
        CHolder h;
        h.m_ordered = {{"z", 2}, {"a", 1}};
        h.m_hashed = {{"z", 2}, {"a", 1}};
        auto type_ptr = map_type<std::string, int>(string_type(), integer_type<int>(0, 10));
        LO6RS_TEST_CHECK(type_ptr->kind() == TypeKind::ASSOCIATIVE);
        LO6RS_TEST_CHECK(type_ptr->orderedKeys() &&
                         type_ptr->keyType()->nativeType() == ilcpl::type_id<std::string>());
        LO6RS_TEST_CHECK(type_ptr->mappedType()->nativeType() == ilcpl::type_id<int>());
        auto entries = type_ptr->entries(h.m_ordered);
        LO6RS_TEST_CHECK(entries.size() == 2 &&
                         memory::any_cast<std::string>(entries[0].first) == "a");
        LO6RS_TEST_CHECK(memory::any_cast<Scores>(type_ptr->composeEntries(entries)) ==
                         h.m_ordered);
        entries.push_back(entries.front());
        LO6RS_TEST_THROWS(type_ptr->composeEntries(entries));
        auto* property_ptr = CHolder::GetStaticClassInfo().properties()[0];
        LO6RS_TEST_CHECK(property_ptr->type().equals(*type_ptr));
        for (auto f_ptr : formats()) {
            std::ostringstream bytes;
            write_object(bytes, h, *f_ptr);
            CHolder b;
            std::istringstream in(bytes.str());
            read_object(in, b, *f_ptr);
            LO6RS_TEST_CHECK(b.m_ordered == h.m_ordered && b.m_hashed == h.m_hashed);
            b.m_hashed.clear();
            b.m_hashed.emplace("a", 1);
            b.m_hashed.emplace("z", 2);
            b.m_hashed.rehash(100);
            std::ostringstream again;
            write_object(again, b, *f_ptr);
            LO6RS_TEST_CHECK(bytes.str() == again.str());
            CContext limit;
            limit.limits().m_maxCollection = 1;
            std::ostringstream bad;
            LO6RS_TEST_THROWS(type_ptr->write(bad, &h.m_ordered, *f_ptr, limit));
            std::ostringstream raw;
            write_dispatch(static_cast<ConfiguredFormats*>(nullptr), *f_ptr, raw, h.m_ordered, {});
            std::istringstream raw_in(raw.str());
            LO6RS_TEST_CHECK(read_dispatch<Scores>(static_cast<ConfiguredFormats*>(nullptr), *f_ptr,
                                                   raw_in, {}) == h.m_ordered);
            for (std::size_t i = 0; i < raw.str().size(); ++i) {
                std::istringstream truncated(raw.str().substr(0, i));
                Scores unchanged{{"unchanged", 3}};
                LO6RS_TEST_THROWS(type_ptr->read(truncated, &unchanged, *f_ptr, {}));
                LO6RS_TEST_CHECK(unchanged == Scores({{"unchanged", 3}}));
            }
        }
        for (auto bad_ptr :
             {R"([["a";1;];["a";2;];])", R"([["a";11;];])", R"([["a";];])", R"([["a";1;2;];])"}) {
            std::istringstream in(bad_ptr);
            auto before = h.m_ordered;
            LO6RS_TEST_THROWS(type_ptr->read(in, &h.m_ordered, format<CText>(), {}));
            LO6RS_TEST_CHECK(h.m_ordered == before);
        }
        editor::CSession ed;
        ed.select(h);
        ed.setMapEntry("ordered", std::string("a"), 8);
        LO6RS_TEST_CHECK(h.m_ordered.at("a") == 8 && ed.undo() && h.m_ordered.at("a") == 1);
        ed.setMapEntry("ordered", std::string("new"), 3);
        LO6RS_TEST_CHECK(h.m_ordered.at("new") == 3);
        ed.eraseMapEntry("ordered", std::string("new"));
        LO6RS_TEST_CHECK(!h.m_ordered.contains("new") && ed.undo() && h.m_ordered.at("new") == 3);
        ed.renameMapKey("ordered", std::string("new"), std::string("renamed"));
        LO6RS_TEST_CHECK(!h.m_ordered.contains("new") && h.m_ordered.at("renamed") == 3);
        LO6RS_TEST_CHECK(ed.undo() && h.m_ordered.at("new") == 3 &&
                         !h.m_ordered.contains("renamed"));
        LO6RS_TEST_THROWS(ed.renameMapKey("ordered", std::string("new"), std::string("a")));
        LO6RS_TEST_THROWS(
            ed.renameMapKey("ordered", std::string("missing"), std::string("absent")));
        LO6RS_TEST_CHECK(h.m_ordered.at("new") == 3 && h.m_ordered.at("a") == 1);
        LO6RS_TEST_THROWS(ed.setMapEntry("ordered", std::string("a"), 11));
        LO6RS_TEST_THROWS(ed.eraseMapEntry("ordered", std::string("missing")));
        LO6RS_TEST_CHECK(h.m_ordered.at("a") == 1);
        ed.select(std::as_const(h));
        LO6RS_TEST_THROWS(ed.eraseMapEntry("ordered", std::string("a")));
        scripting::CSession script;
        auto token = script.bind(h);
        // Explicitly wrap the inner vector in Value: a single nested Array in
        // braces can select the vector copy constructor instead on Clang.
        LO6RS_TEST_THROWS(script.set(token, "hashed", scripting::Array{std::string("b"), 7.0}));
        LO6RS_TEST_CHECK(h.m_hashed == HashScores({{"z", 2}, {"a", 1}}));
        script.set(token, "hashed",
                   scripting::Array{scripting::CValue{scripting::Array{std::string("b"), 7.0}}});
        LO6RS_TEST_CHECK(h.m_hashed == HashScores({{"b", 7}}));
        auto out = std::get<scripting::Array>(script.get(token, "hashed"));
        LO6RS_TEST_CHECK(out.size() == 1 &&
                         std::get<double>(std::get<scripting::Array>(out[0])[1]) == 7);
        LO6RS_TEST_THROWS(script.set(token, "hashed",
                                     scripting::Array{scripting::Array{std::string("b"), 1.0},
                                                      scripting::Array{std::string("b"), 2.0}}));
        LO6RS_TEST_CHECK(h.m_hashed == HashScores({{"b", 7}}));
        h.m_children["one"] = std::make_shared<CLeaf>();
        h.m_children["one"]->m_n = 6;
        h.m_children["two"] = h.m_children["one"];
        for (auto f_ptr : formats()) {
            std::stringstream graph_bytes;
            write_graph(graph_bytes, h, *f_ptr);
            auto graph = read_graph(graph_bytes, *f_ptr);
            auto& root = dynamic_cast<CHolder&>(graph.root());
            LO6RS_TEST_CHECK(root.m_children.at("one") == root.m_children.at("two") &&
                             root.m_children.at("one")->m_n == 6);
            std::ostringstream tree_bytes;
            LO6RS_TEST_THROWS(write_tree(tree_bytes, h, *f_ptr));
        }
        h.m_children.erase("two");
        h.m_pBroad = std::make_shared<CLeaf>();
        static_cast<CLeaf&>(*h.m_pBroad).m_n = 4;
        std::ostringstream tree_bytes;
        write_tree(tree_bytes, h, format<CText>());
        auto unknown = tree_bytes.str();
        std::size_t replacements = 0;
        for (auto at = unknown.find("\"Leaf\""); at != std::string::npos;
             at = unknown.find("\"Leaf\"", at + 14)) {
            unknown.replace(at, 6, "\"Missing Leaf\"");
            ++replacements;
        }
        LO6RS_TEST_CHECK(replacements == 2);
        CContext recover;
        recover.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        recover.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream unknown_in(unknown);
        auto recovered_ptr = read_tree(unknown_in, format<CText>(), recover);
        auto& recovered_holder = dynamic_cast<CHolder&>(*recovered_ptr);
        LO6RS_TEST_CHECK(recovered_holder.m_children.at("one")->genericData()->m_unknownClassName ==
                         "Missing Leaf");
        LO6RS_TEST_CHECK(dynamic_cast<CLeaf*>(recovered_holder.m_pBroad.get()));
        LO6RS_TEST_CHECK(recovered_holder.m_pBroad->genericData()->m_pUnknownClass ==
                         recovered_holder.m_children.at("one")->genericData()->m_pUnknownClass);
        // Graph scanning must find the same constraint in map values, even
        // when the first encounter is through a broad property.
        h.m_pBroad = h.m_children.at("one");
        std::ostringstream graph_out;
        write_graph(graph_out, h, format<CText>());
        auto graph_unknown = graph_out.str();
        for (auto at = graph_unknown.find("\"Leaf\""); at != std::string::npos;
             at = graph_unknown.find("\"Leaf\"", at + 14))
            graph_unknown.replace(at, 6, "\"Missing Leaf\"");
        std::istringstream graph_in(graph_unknown);
        auto recovered_graph = read_graph(graph_in, format<CText>(), recover);
        auto& g = dynamic_cast<CHolder&>(recovered_graph.root());
        LO6RS_TEST_CHECK(g.m_pBroad == g.m_children.at("one") &&
                         dynamic_cast<CLeaf*>(g.m_pBroad.get()));
        h.m_pBroad.reset();
        h.m_children.clear();
        h.m_embedded[1].m_n = 3;
        h.m_embedded[2].m_n = 4;
        std::ostringstream embedded_out;
        write_tree(embedded_out, h, format<CText>());
        auto embedded_bytes = embedded_out.str();
        for (auto [native, extra] : {std::pair{3, "8"}, std::pair{4, "2.5"}}) {
            auto needle = "\"N\" = " + std::to_string(native) + ";";
            auto at = embedded_bytes.find(needle);
            LO6RS_TEST_CHECK(at != std::string::npos);
            embedded_bytes.insert(at + needle.size(), std::string("\n\"Extra\" = ") + extra + ";");
        }
        recover.policy().m_unknownPropertyCandidates = [](const auto&, const auto&, const auto&) {
            return memory::Vector<TypePtr>{integer_type<int>(), float_type<double>()};
        };
        recover.policy().m_bPromoteUnknownProperties = true;
        std::istringstream embedded_in(embedded_bytes);
        auto embedded_ptr = read_tree(embedded_in, format<CText>(), recover);
        auto& values = dynamic_cast<CHolder&>(*embedded_ptr).m_embedded;
        auto first_ptr = values.at(1).genericData();
        auto second_ptr = values.at(2).genericData();
        LO6RS_TEST_CHECK(first_ptr && second_ptr && first_ptr->m_pUnknownDefinitions &&
                         first_ptr->m_pUnknownDefinitions == second_ptr->m_pUnknownDefinitions);
        LO6RS_TEST_CHECK(first_ptr->m_pUnknownDefinitions->m_instanceCount == 2);
        LO6RS_TEST_CHECK(first_ptr->m_properties[0].m_pPromoted->get<double>() == 8.0);
        LO6RS_TEST_CHECK(second_ptr->m_properties[0].m_pPromoted->get<double>() == 2.5);
        // Provider-backed staging and destination allocator preservation.
        using PairAllocator = std::pmr::polymorphic_allocator<std::pair<const int, int>>;
        using PmrMap = std::pmr::map<int, int>;
        auto pmr_type_ptr = map_type<int, int, std::less<int>, PairAllocator>(integer_type<int>(),
                                                                              integer_type<int>());
        std::pmr::monotonic_buffer_resource local;
        PmrMap pmr(&local);
        pmr.emplace(8, 9);
        auto pmr_box = pmr_type_ptr->copyValue(&pmr);
        LO6RS_TEST_CHECK(memory::any_cast<const PmrMap&>(pmr_box).get_allocator().resource() ==
                         memory::resource());
        auto pmr_next = pmr_type_ptr->mapSet(pmr_box, 7, 6);
        pmr_type_ptr->assignValue(&pmr, pmr_next);
        LO6RS_TEST_CHECK(pmr.get_allocator().resource() == &local && pmr.at(7) == 6);
        std::stringstream pmr_bytes;
        pmr_type_ptr->write(pmr_bytes, &pmr, format<CBinary>(), {});
        PmrMap pmr_copy(&local);
        pmr_type_ptr->read(pmr_bytes, &pmr_copy, format<CBinary>(), {});
        LO6RS_TEST_CHECK(pmr_copy == pmr && pmr_copy.get_allocator().resource() == &local);
        using PmrHash = std::pmr::unordered_map<int, int>;
        auto hash_type_ptr =
            unordered_map_type<int, int, std::hash<int>, std::equal_to<int>, PairAllocator>(
                integer_type<int>(), integer_type<int>());
        PmrHash pmr_hash(&local);
        pmr_hash.emplace(9, 3);
        std::stringstream hash_bytes;
        hash_type_ptr->write(hash_bytes, &pmr_hash, format<CWire>(), {});
        auto hash_box = hash_type_ptr->readDefault(hash_bytes, format<CWire>(), {});
        LO6RS_TEST_CHECK(memory::any_cast<const PmrHash&>(hash_box) == pmr_hash);
        LO6RS_TEST_CHECK(memory::any_cast<const PmrHash&>(hash_box).get_allocator().resource() ==
                         memory::resource());
        std::cout << "associative types PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_associative

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_associative::run();
}
#endif
