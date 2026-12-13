#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_dynamic_properties {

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
struct CLeaf : CObject {
    int m_n = 0;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CLeaf, CUnknownLeaf, "UnknownLeaf", "Unknown Leaf")
LO6RS_BEGIN_CLASS_NAMED(CLeaf, "Leaf", "Leaf")
LO6RS_PROPERTY_NAMED(m_n, "n", "N", integer_type<int>());
LO6RS_END_CLASS()
struct CRoot : CObject {
    static inline int sm_live = 0;
    CRoot() {
        ++sm_live;
    }
    CRoot(const CRoot& other) : CObject(other), m_pBroad(other.m_pBroad), m_pChild(other.m_pChild) {
        ++sm_live;
    }
    CRoot& operator=(const CRoot&) = default;
    ~CRoot() override {
        --sm_live;
    }
    std::shared_ptr<CObject> m_pBroad;
    std::shared_ptr<CLeaf> m_pChild;
    LO6RS_DECLARE_CLASS(CRoot, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CRoot, "Root", "Root")
LO6RS_PROPERTY_NAMED(m_pBroad, "broad", "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CLeaf>());
LO6RS_END_CLASS()
int run() {
    try {
        CRoot r;
        LO6RS_TEST_CHECK(!dynamic_property_schema());
        LO6RS_TEST_THROWS(r.addDynamicProperty("Label", "string", std::string("disabled")));
        LO6RS_TEST_CHECK(r.dynamicProperties().empty());
        {
            std::ostringstream normal;
            write_object(normal, r, format<CText>());
            auto bytes = normal.str();
            bytes.insert(bytes.rfind('}'), "\n\"Dynamic Properties\" = [];\n");
            CContext ignoring;
            ignoring.policy().m_unknownFields = UnknownFieldPolicy::IGNORE;
            std::istringstream disabled(bytes);
            LO6RS_TEST_THROWS(read_object(disabled, r, format<CText>(), ignoring));
            CContext preserving;
            preserving.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
            std::istringstream captured(bytes);
            read_object(captured, r, format<CText>(), preserving);
            LO6RS_TEST_CHECK(r.genericData() && r.genericProperties().size() == 1);
            r.replaceGenericData(nullptr);
        }
        configure_dynamic_properties({{"string", string_type()},
                                      {"int", integer_type<int>(0, 10)},
                                      {"leaf", shared_object_type<CLeaf>()},
                                      {"embedded", object_type<CLeaf>()},
                                      {"root", shared_object_type<CRoot>()}});
        LO6RS_TEST_THROWS(configure_dynamic_properties({{"string", string_type()}}));
        r.addDynamicProperty("Label", "string", std::string("hello"));
        r.addDynamicProperty("Count", "int", 3);
        LO6RS_TEST_THROWS(r.addDynamicProperty("Child", "string", std::string("collision")));
        LO6RS_TEST_THROWS(r.addDynamicProperty("child", "string", std::string("collision")));
        LO6RS_TEST_THROWS(r.addDynamicProperty("Label", "string", std::string("duplicate")));
        LO6RS_TEST_THROWS(r.addDynamicProperty("Bad", "int", 11));
        LO6RS_TEST_THROWS(r.addDynamicProperty("Bad", "missing", 1));
        LO6RS_TEST_CHECK(r.dynamicProperties().size() == 2);
        CRoot copy = r;
        copy.setDynamicProperty("Label", std::string("copy"));
        LO6RS_TEST_CHECK(r.dynamicProperty("Label").m_value.get<std::string>() == "hello");
        LO6RS_TEST_CHECK(copy.dynamicProperty("Label").m_value.get<std::string>() == "copy");
        CLeaf l;
        l.addDynamicProperty("Label", "int", 2);
        LO6RS_TEST_CHECK(l.dynamicProperty("Label").m_value.get<int>() == 2);
        auto view = reflected_property(CObjectView(r), "Label");
        LO6RS_TEST_CHECK(view.dynamic() && !view.inferred() && !view.nativeProperty());
        view.assign(std::string("view"));
        LO6RS_TEST_CHECK(r.dynamicProperty("Label").m_value.get<std::string>() == "view");
        editor::CSession ed;
        ed.select(r);
        ed.edit("Label", std::string("edit"));
        LO6RS_TEST_CHECK(r.dynamicProperty("Label").m_value.get<std::string>() == "edit" &&
                         ed.undo());
        LO6RS_TEST_CHECK(r.dynamicProperty("Label").m_value.get<std::string>() == "view");
        ed.addDynamic("Extra", "int", 7);
        ed.renameDynamic("Extra", "Renamed");
        LO6RS_TEST_CHECK(r.dynamicProperty("Renamed").m_value.get<int>() == 7 && ed.undo());
        LO6RS_TEST_CHECK(r.dynamicProperty("Extra").m_value.get<int>() == 7);
        ed.eraseDynamic("Extra");
        LO6RS_TEST_THROWS(r.dynamicProperty("Extra"));
        LO6RS_TEST_CHECK(ed.undo() && r.dynamicProperty("Extra").m_value.get<int>() == 7);
        LO6RS_TEST_THROWS(ed.renameDynamic("Extra", "Label"));
        LO6RS_TEST_THROWS(ed.edit("Count", 99));
        scripting::CSession js;
        auto token = js.bind(r);
        js.set(token, "Count", 5.0);
        LO6RS_TEST_CHECK(r.dynamicProperty("Count").m_value.get<int>() == 5);
        // Dynamic fields have authoritative type defaults, even though they
        // have no native CProperty. Reset uses ordinary undo/redo semantics.
        ed.reset("Count");
        LO6RS_TEST_CHECK(r.dynamicProperty("Count").m_value.get<int>() == 0);
        LO6RS_TEST_CHECK(ed.undo() && r.dynamicProperty("Count").m_value.get<int>() == 5);
        LO6RS_TEST_CHECK(ed.redo() && r.dynamicProperty("Count").m_value.get<int>() == 0);
        LO6RS_TEST_CHECK(ed.undo() && r.dynamicProperty("Count").m_value.get<int>() == 5);
        LO6RS_TEST_THROWS(ed.reset("Missing"));
        {
            editor::CSession read_only;
            read_only.select(std::as_const(r));
            LO6RS_TEST_THROWS(read_only.reset("Count"));
            LO6RS_TEST_CHECK(r.dynamicProperty("Count").m_value.get<int>() == 5);
        }
        LO6RS_TEST_CHECK(!r.genericData());
        {
            editor::CSession transient(editor::HistoryRetention::DISCARD);
            transient.select(r);
            bool reached_failure_bool = false;
            LO6RS_TEST_THROWS(transient.transaction([&](editor::CSession& e) {
                e.renameDynamic("Extra", "Temporary");
                e.edit("Count", 7);
                e.eraseDynamic("Label");
                reached_failure_bool = true;
                e.edit("Count", 99);
            }));
            LO6RS_TEST_CHECK(reached_failure_bool);
            LO6RS_TEST_CHECK(r.dynamicProperty("Extra").m_value.get<int>() == 7);
            LO6RS_TEST_CHECK(r.dynamicProperty("Count").m_value.get<int>() == 5);
            LO6RS_TEST_CHECK(r.dynamicProperty("Label").m_value.get<std::string>() == "view");
            transient.transaction([&](editor::CSession& e) {
                e.addDynamic("Temporary", "int", 3);
                e.edit("Temporary", 4);
            });
            LO6RS_TEST_CHECK(r.dynamicProperty("Temporary").m_value.get<int>() == 4);
            transient.eraseDynamic("Temporary");
            LO6RS_TEST_CHECK(!transient.undo() && !transient.redo());
        }
        {
            editor::CSession duplicate;
            duplicate.select(r);
            auto& cloned = duplicate.duplicate("clone");
            LO6RS_TEST_CHECK(cloned.dynamicProperty("Count").m_value.get<int>() == 5);
            cloned.setDynamicProperty("Count", 6);
            LO6RS_TEST_CHECK(r.dynamicProperty("Count").m_value.get<int>() == 5);
        }
        auto stale = reflected_property(CObjectView(r), "Extra");
        r.renameDynamicProperty("Extra", "Renamed");
        LO6RS_TEST_THROWS(stale.boxed());
        r.renameDynamicProperty("Renamed", "Extra");
        auto read_only = reflected_property(CObjectView(static_cast<const CRoot&>(r)), "Count");
        LO6RS_TEST_THROWS(read_only.assign(2));
        LO6RS_TEST_THROWS(with_generic_added(r, "Count", "9", &format<CText>()));
        r.m_pChild = std::make_shared<CLeaf>();
        r.m_pChild->m_n = 7;
        r.addDynamicProperty("Object", "leaf", r.m_pChild);
        for (auto f_ptr : formats()) {
            std::stringstream out;
            write_graph(out, r, *f_ptr);
            auto graph = read_graph(out, *f_ptr);
            auto& root = dynamic_cast<CRoot&>(graph.root());
            LO6RS_TEST_CHECK(root.dynamicProperty("Object").m_value.get<std::shared_ptr<CLeaf>>() ==
                             root.m_pChild);
            LO6RS_TEST_CHECK(root.dynamicProperty("Count").m_value.get<int>() == 5);
            LO6RS_TEST_CHECK(!root.genericData());
            std::ostringstream denied;
            LO6RS_TEST_THROWS(write_tree(denied, r, *f_ptr));
        }
        r.m_pChild.reset();
        r.m_pBroad = std::make_shared<CLeaf>();
        for (auto f_ptr : formats()) {
            std::stringstream out;
            write_tree(out, r, *f_ptr);
            auto tree_ptr = read_tree(out, *f_ptr);
            auto& root = dynamic_cast<CRoot&>(*tree_ptr);
            LO6RS_TEST_CHECK(
                root.dynamicProperty("Object").m_value.get<std::shared_ptr<CLeaf>>()->m_n == 7);
            LO6RS_TEST_CHECK(root.dynamicProperty("Label").m_value.get<std::string>() == "view");
        }
        // The dynamic object's narrower declared type participates in population-wide
        // discovery even when a different instance of the same unknown class is broad.
        std::ostringstream text;
        write_tree(text, r, format<CText>());
        auto bytes = text.str();
        for (auto at = bytes.find("\"Leaf\""); at != std::string::npos;
             at = bytes.find("\"Leaf\"", at + 14))
            bytes.replace(at, 6, "\"Missing Leaf\"");
        CContext recover;
        recover.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        recover.policy().m_unknownFields = UnknownFieldPolicy::PRESERVE;
        std::istringstream unknown(bytes);
        auto recovered_ptr = read_tree(unknown, format<CText>(), recover);
        auto& unknown_root = dynamic_cast<CRoot&>(*recovered_ptr);
        LO6RS_TEST_CHECK(dynamic_cast<CLeaf*>(unknown_root.m_pBroad.get()));
        LO6RS_TEST_CHECK(unknown_root.dynamicProperty("Object")
                             .m_value.get<std::shared_ptr<CLeaf>>()
                             ->genericData());
        r.m_pBroad.reset();
        r.eraseDynamicProperty("Object");
        std::ostringstream direct;
        write_object(direct, r, format<CText>());
        auto bad = direct.str();
        auto at = bad.find("\"string\"");
        LO6RS_TEST_CHECK(at != std::string::npos);
        bad.replace(at, 8, "\"unregistered\"");
        CRoot unchanged = r;
        std::istringstream malformed(bad);
        LO6RS_TEST_THROWS(read_object(malformed, unchanged, format<CText>(), recover));
        LO6RS_TEST_CHECK(unchanged.dynamicProperty("Count").m_value.get<int>() == 5);
        LO6RS_TEST_CHECK(unchanged.dynamicProperty("Label").m_value.get<std::string>() == "view");
        // Both ordinary graph and tree code must collect final embedded dynamic values.
        r.addDynamicProperty("Embedded", "embedded", CLeaf{});
        for (bool graph_bool : {false, true}) {
            std::ostringstream encoded;
            if (graph_bool)
                write_graph(encoded, r, format<CText>());
            else
                write_tree(encoded, r, format<CText>());
            auto embedded_bytes = encoded.str();
            auto field = embedded_bytes.find("\"N\" =");
            LO6RS_TEST_CHECK(field != std::string::npos);
            auto end = embedded_bytes.find('\n', field);
            LO6RS_TEST_CHECK(end != std::string::npos);
            embedded_bytes.insert(end, "\n\"Extra Sample\" = 17;");
            std::istringstream input(embedded_bytes);
            if (graph_bool) {
                auto loaded = read_graph(input, format<CText>(), recover);
                const auto& embedded =
                    loaded.root().dynamicProperty("Embedded").m_value.get<CLeaf>();
                LO6RS_TEST_CHECK(embedded.genericData() &&
                                 embedded.genericData()->m_pUnknownDefinitions);
            } else {
                auto loaded_ptr = read_tree(input, format<CText>(), recover);
                const auto& embedded = loaded_ptr->dynamicProperty("Embedded").m_value.get<CLeaf>();
                LO6RS_TEST_CHECK(embedded.genericData() &&
                                 embedded.genericData()->m_pUnknownDefinitions);
            }
        }
        // A failed graph read must not leak an installed dynamic owning cycle.
        {
            auto a_ptr = std::make_shared<CRoot>();
            auto b_ptr = std::make_shared<CRoot>();
            a_ptr->addDynamicProperty("Next", "root", b_ptr);
            b_ptr->addDynamicProperty("Next", "root", a_ptr);
            std::ostringstream out;
            write_graph(out, *a_ptr, format<CText>());
            a_ptr->eraseDynamicProperty("Next");
            b_ptr->eraseDynamicProperty("Next");
            a_ptr.reset();
            b_ptr.reset();
            auto prior = CRoot::sm_live;
            auto cycle_bytes = out.str();
            auto end = cycle_bytes.find_last_not_of(" \t\r\n");
            LO6RS_TEST_CHECK(end != std::string::npos && cycle_bytes[end] == '}');
            cycle_bytes.erase(end);
            std::istringstream truncated_cycle(cycle_bytes);
            LO6RS_TEST_THROWS(read_graph(truncated_cycle, format<CText>()));
            LO6RS_TEST_CHECK(CRoot::sm_live == prior);
        }
        std::cout << "intentional dynamic properties: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_dynamic_properties

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_dynamic_properties::run();
}
#endif
