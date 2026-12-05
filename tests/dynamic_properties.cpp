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
    int n = 0;
    LO6RS_DECLARE_CLASS(Leaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Leaf, UnknownLeaf, "Unknown Leaf")
LO6RS_BEGIN_CLASS(Leaf, "Leaf")
LO6RS_PROPERTY(n, "N", integer_type<int>());
LO6RS_END_CLASS()
struct Root : CObject {
    static inline int live = 0;
    Root() {
        ++live;
    }
    Root(const Root& other) : CObject(other), broad(other.broad), child(other.child) {
        ++live;
    }
    Root& operator=(const Root&) = default;
    ~Root() override {
        --live;
    }
    std::shared_ptr<CObject> broad;
    std::shared_ptr<Leaf> child;
    LO6RS_DECLARE_CLASS(Root, CObject);
};
LO6RS_BEGIN_CLASS(Root, "Root")
LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY(child, "Child", shared_object_type<Leaf>());
LO6RS_END_CLASS()
int main() {
    try {
        Root r;
        CHECK(!dynamic_property_schema());
        THROWS(r.add_dynamic_property("Label", "string", std::string("disabled")));
        CHECK(r.dynamic_properties().empty());
        {
            std::ostringstream normal;
            write_object(normal, r, format<Text>());
            auto bytes = normal.str();
            bytes.insert(bytes.rfind('}'), "\n\"Dynamic Properties\" = [];\n");
            Context ignoring;
            ignoring.unknown_fields = UnknownFieldPolicy::IGNORE;
            std::istringstream disabled(bytes);
            THROWS(read_object(disabled, r, format<Text>(), ignoring));
            Context preserving;
            preserving.unknown_fields = UnknownFieldPolicy::PRESERVE;
            std::istringstream captured(bytes);
            read_object(captured, r, format<Text>(), preserving);
            CHECK(r.generic_data() && r.generic_properties().size() == 1);
            r.replace_generic_data(nullptr);
        }
        configure_dynamic_properties({{"string", string_type()},
                                      {"int", integer_type<int>(0, 10)},
                                      {"leaf", shared_object_type<Leaf>()},
                                      {"embedded", object_type<Leaf>()},
                                      {"root", shared_object_type<Root>()}});
        THROWS(configure_dynamic_properties({{"string", string_type()}}));
        r.add_dynamic_property("Label", "string", std::string("hello"));
        r.add_dynamic_property("Count", "int", 3);
        THROWS(r.add_dynamic_property("Child", "string", std::string("collision")));
        THROWS(r.add_dynamic_property("child", "string", std::string("collision")));
        THROWS(r.add_dynamic_property("Label", "string", std::string("duplicate")));
        THROWS(r.add_dynamic_property("Bad", "int", 11));
        THROWS(r.add_dynamic_property("Bad", "missing", 1));
        CHECK(r.dynamic_properties().size() == 2);
        Root copy = r;
        copy.set_dynamic_property("Label", std::string("copy"));
        CHECK(r.dynamic_property("Label").value.get<std::string>() == "hello");
        CHECK(copy.dynamic_property("Label").value.get<std::string>() == "copy");
        Leaf l;
        l.add_dynamic_property("Label", "int", 2);
        CHECK(l.dynamic_property("Label").value.get<int>() == 2);
        auto view = reflected_property(CObjectView(r), "Label");
        CHECK(view.dynamic() && !view.inferred() && !view.native_property());
        view.assign(std::string("view"));
        CHECK(r.dynamic_property("Label").value.get<std::string>() == "view");
        editor::Session ed;
        ed.select(r);
        ed.edit("Label", std::string("edit"));
        CHECK(r.dynamic_property("Label").value.get<std::string>() == "edit" && ed.undo());
        CHECK(r.dynamic_property("Label").value.get<std::string>() == "view");
        ed.add_dynamic("Extra", "int", 7);
        ed.rename_dynamic("Extra", "Renamed");
        CHECK(r.dynamic_property("Renamed").value.get<int>() == 7 && ed.undo());
        CHECK(r.dynamic_property("Extra").value.get<int>() == 7);
        ed.erase_dynamic("Extra");
        THROWS(r.dynamic_property("Extra"));
        CHECK(ed.undo() && r.dynamic_property("Extra").value.get<int>() == 7);
        THROWS(ed.rename_dynamic("Extra", "Label"));
        THROWS(ed.edit("Count", 99));
        scripting::Session js;
        auto token = js.bind(r);
        js.set(token, "Count", 5.0);
        CHECK(r.dynamic_property("Count").value.get<int>() == 5);
        // Dynamic fields have authoritative type defaults, even though they
        // have no native CProperty. Reset uses ordinary undo/redo semantics.
        ed.reset("Count");
        CHECK(r.dynamic_property("Count").value.get<int>() == 0);
        CHECK(ed.undo() && r.dynamic_property("Count").value.get<int>() == 5);
        CHECK(ed.redo() && r.dynamic_property("Count").value.get<int>() == 0);
        CHECK(ed.undo() && r.dynamic_property("Count").value.get<int>() == 5);
        THROWS(ed.reset("Missing"));
        {
            editor::Session read_only;
            read_only.select(std::as_const(r));
            THROWS(read_only.reset("Count"));
            CHECK(r.dynamic_property("Count").value.get<int>() == 5);
        }
        CHECK(!r.generic_data());
        {
            editor::Session transient(editor::HistoryRetention::DISCARD);
            transient.select(r);
            bool reached_failure = false;
            THROWS(transient.transaction([&](editor::Session& e) {
                e.rename_dynamic("Extra", "Temporary");
                e.edit("Count", 7);
                e.erase_dynamic("Label");
                reached_failure = true;
                e.edit("Count", 99);
            }));
            CHECK(reached_failure);
            CHECK(r.dynamic_property("Extra").value.get<int>() == 7);
            CHECK(r.dynamic_property("Count").value.get<int>() == 5);
            CHECK(r.dynamic_property("Label").value.get<std::string>() == "view");
            transient.transaction([&](editor::Session& e) {
                e.add_dynamic("Temporary", "int", 3);
                e.edit("Temporary", 4);
            });
            CHECK(r.dynamic_property("Temporary").value.get<int>() == 4);
            transient.erase_dynamic("Temporary");
            CHECK(!transient.undo() && !transient.redo());
        }
        {
            editor::Session duplicate;
            duplicate.select(r);
            auto& cloned = duplicate.duplicate("clone");
            CHECK(cloned.dynamic_property("Count").value.get<int>() == 5);
            cloned.set_dynamic_property("Count", 6);
            CHECK(r.dynamic_property("Count").value.get<int>() == 5);
        }
        auto stale = reflected_property(CObjectView(r), "Extra");
        r.rename_dynamic_property("Extra", "Renamed");
        THROWS(stale.boxed());
        r.rename_dynamic_property("Renamed", "Extra");
        auto read_only = reflected_property(CObjectView(static_cast<const Root&>(r)), "Count");
        THROWS(read_only.assign(2));
        THROWS(with_generic_added(r, "Count", "9", &format<Text>()));
        r.child = std::make_shared<Leaf>();
        r.child->n = 7;
        r.add_dynamic_property("Object", "leaf", r.child);
        for (auto f : formats()) {
            std::stringstream out;
            write_graph(out, r, *f);
            auto graph = read_graph(out, *f);
            auto& root = dynamic_cast<Root&>(graph.root());
            CHECK(root.dynamic_property("Object").value.get<std::shared_ptr<Leaf>>() == root.child);
            CHECK(root.dynamic_property("Count").value.get<int>() == 5);
            CHECK(!root.generic_data());
            std::ostringstream denied;
            THROWS(write_tree(denied, r, *f));
        }
        r.child.reset();
        r.broad = std::make_shared<Leaf>();
        for (auto f : formats()) {
            std::stringstream out;
            write_tree(out, r, *f);
            auto tree = read_tree(out, *f);
            auto& root = dynamic_cast<Root&>(*tree);
            CHECK(root.dynamic_property("Object").value.get<std::shared_ptr<Leaf>>()->n == 7);
            CHECK(root.dynamic_property("Label").value.get<std::string>() == "view");
        }
        // The dynamic object's narrower declared type participates in population-wide
        // discovery even when a different instance of the same unknown class is broad.
        std::ostringstream text;
        write_tree(text, r, format<Text>());
        auto bytes = text.str();
        for (auto at = bytes.find("\"Leaf\""); at != std::string::npos;
             at = bytes.find("\"Leaf\"", at + 14))
            bytes.replace(at, 6, "\"Missing Leaf\"");
        Context recover;
        recover.unknown_classes = UnknownClassPolicy::PRESERVE;
        recover.unknown_fields = UnknownFieldPolicy::PRESERVE;
        std::istringstream unknown(bytes);
        auto recovered = read_tree(unknown, format<Text>(), recover);
        auto& unknown_root = dynamic_cast<Root&>(*recovered);
        CHECK(dynamic_cast<Leaf*>(unknown_root.broad.get()));
        CHECK(unknown_root.dynamic_property("Object")
                  .value.get<std::shared_ptr<Leaf>>()
                  ->generic_data());
        r.broad.reset();
        r.erase_dynamic_property("Object");
        std::ostringstream direct;
        write_object(direct, r, format<Text>());
        auto bad = direct.str();
        auto at = bad.find("\"string\"");
        CHECK(at != std::string::npos);
        bad.replace(at, 8, "\"unregistered\"");
        Root unchanged = r;
        std::istringstream malformed(bad);
        THROWS(read_object(malformed, unchanged, format<Text>(), recover));
        CHECK(unchanged.dynamic_property("Count").value.get<int>() == 5);
        CHECK(unchanged.dynamic_property("Label").value.get<std::string>() == "view");
        // Both ordinary graph and tree code must collect final embedded dynamic values.
        r.add_dynamic_property("Embedded", "embedded", Leaf{});
        for (bool graph : {false, true}) {
            std::ostringstream encoded;
            if (graph)
                write_graph(encoded, r, format<Text>());
            else
                write_tree(encoded, r, format<Text>());
            auto embedded_bytes = encoded.str();
            auto field = embedded_bytes.find("\"N\" =");
            CHECK(field != std::string::npos);
            auto end = embedded_bytes.find('\n', field);
            CHECK(end != std::string::npos);
            embedded_bytes.insert(end, "\n\"Extra Sample\" = 17;");
            std::istringstream input(embedded_bytes);
            if (graph) {
                auto loaded = read_graph(input, format<Text>(), recover);
                const auto& embedded = loaded.root().dynamic_property("Embedded").value.get<Leaf>();
                CHECK(embedded.generic_data() && embedded.generic_data()->unknown_definitions);
            } else {
                auto loaded = read_tree(input, format<Text>(), recover);
                const auto& embedded = loaded->dynamic_property("Embedded").value.get<Leaf>();
                CHECK(embedded.generic_data() && embedded.generic_data()->unknown_definitions);
            }
        }
        // A failed graph read must not leak an installed dynamic owning cycle.
        {
            auto a = std::make_shared<Root>();
            auto b = std::make_shared<Root>();
            a->add_dynamic_property("Next", "root", b);
            b->add_dynamic_property("Next", "root", a);
            std::ostringstream out;
            write_graph(out, *a, format<Text>());
            a->erase_dynamic_property("Next");
            b->erase_dynamic_property("Next");
            a.reset();
            b.reset();
            auto prior = Root::live;
            auto cycle_bytes = out.str();
            auto end = cycle_bytes.find_last_not_of(" \t\r\n");
            CHECK(end != std::string::npos && cycle_bytes[end] == '}');
            cycle_bytes.erase(end);
            std::istringstream truncated_cycle(cycle_bytes);
            THROWS(read_graph(truncated_cycle, format<Text>()));
            CHECK(Root::live == prior);
        }
        std::cout << "intentional dynamic properties: pass\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
