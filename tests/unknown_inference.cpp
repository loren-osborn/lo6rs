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
        } catch (const Error&) {                                                                   \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct Behavior : CObject {
    int rank = 1;
    std::weak_ptr<Behavior> peer;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(Behavior, CObject);
};
struct UnknownBehavior : Behavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(UnknownBehavior, Behavior);
};
struct Future : Behavior {
    std::string extra = "extra";
    int score() const override {
        return rank;
    }
    LO6RS_DECLARE_CLASS(Future, Behavior);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};
struct World : CObject {
    std::shared_ptr<CObject> broad, second;
    std::vector<std::optional<std::shared_ptr<Behavior>>> narrow;
    std::shared_ptr<Other> incompatible;
    LO6RS_DECLARE_CLASS(World, CObject);
};
LO6RS_REGISTER_UNKNOWN(Behavior, UnknownBehavior)
LO6RS_DEFINE_UNKNOWN_OBJECT(Other, UnknownOther, "Unknown Other")
LO6RS_BEGIN_CLASS(Behavior, "Behavior") LO6RS_PROPERTY(rank, "Rank", integer_type<int>());
LO6RS_PROPERTY(peer, "Peer", weak_object_type<Behavior>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(UnknownBehavior, "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Future, "Future Known") LO6RS_PROPERTY(extra, "Extra", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Other")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(World, "World") LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY(second, "Second", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow, "Narrow",
               sequence_type<std::optional<std::shared_ptr<Behavior>>>(
                   optional_type(shared_object_type<Behavior>())));
LO6RS_PROPERTY(incompatible, "Incompatible", shared_object_type<Other>());
LO6RS_END_CLASS()
int main() {
    try {
        World w;
        auto b = std::make_shared<Future>();
        b->rank = 7;
        auto b2 = std::make_shared<Future>();
        b2->rank = 9;
        b->peer = b2;
        w.broad = b;
        w.second = b2;
        w.narrow = {b, b};
        std::stringstream ss;
        write_graph(ss, w, format<CLegacyText>());
        auto bytes = ss.str();
        auto name = bytes.find("Future Known");
        CHECK(name != std::string::npos);
        while (name != std::string::npos) {
            bytes.replace(name, 12, "Future Unknown");
            name = bytes.find("Future Known", name + 14);
        }
        Context c;
        c.unknown_classes = UnknownClassPolicy::PRESERVE;
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<CLegacyText>(), c);
        auto& out = dynamic_cast<World&>(graph.root());
        auto p = std::dynamic_pointer_cast<UnknownBehavior>(out.broad);
        CHECK(p && p->rank == 7 && p->generic_properties().size() == 1);
        CHECK(*out.narrow[0] == p && *out.narrow[1] == p);
        auto p2 = std::dynamic_pointer_cast<UnknownBehavior>(out.second);
        CHECK(p2 && p2->rank == 9 && p->peer.lock() == p2);
        std::stringstream again;
        write_graph(again, graph, format<CLegacyText>(), c);
        CHECK(again.str() == bytes);
        // Explicit hints may narrow the inferred target but cannot contradict it.
        auto wrong = c;
        wrong.unknown_base_for = [](std::string_view) { return &Other::static_class_info(); };
        std::istringstream wrong_hint(bytes);
        THROWS(read_graph(wrong_hint, format<CLegacyText>(), wrong));
        auto incompatible = bytes;
        auto pos = incompatible.find("\"Incompatible\" = \"\"");
        CHECK(pos != std::string::npos);
        incompatible.replace(pos, std::string("\"Incompatible\" = \"\"").size(),
                             "\"Incompatible\" = \"2\"");
        std::istringstream bad(incompatible);
        THROWS(read_graph(bad, format<CLegacyText>(), c));
        // The second instance is referenced ONLY through CObject, not by any
        // Behavior pointer. The common serialized class name must nevertheless
        // narrow both instances before either placeholder is constructed.
        b->peer.reset();
        std::ostringstream population_stream;
        write_graph(population_stream, w, format<CLegacyText>());
        auto population = population_stream.str();
        for (auto at = population.find("Future Known"); at != std::string::npos;
             at = population.find("Future Known", at + 14))
            population.replace(at, 12, "Future Unknown");
        std::istringstream population_in(population);
        auto population_graph = read_graph(population_in, format<CLegacyText>(), c);
        auto& population_world = dynamic_cast<World&>(population_graph.root());
        auto second = std::dynamic_pointer_cast<UnknownBehavior>(population_world.second);
        CHECK(second && second->rank == 9 && second != population_world.broad);
        CHECK(second->generic_properties().size() == 1);
        std::ostringstream population_out;
        write_graph(population_out, population_graph, format<CLegacyText>(), c);
        CHECK(population_out.str() == population);
        // Contradictory constraints on different objects of one class are errors.
        auto conflict = population;
        pos = conflict.find("\"Incompatible\" = \"\"");
        CHECK(pos != std::string::npos);
        std::string second_id;
        for (std::size_t i = 0; i < population_graph.size(); ++i)
            if (&population_graph.at(i) == second.get())
                second_id = population_graph.identity(i);
        CHECK(!second_id.empty());
        conflict.replace(pos, std::string("\"Incompatible\" = \"\"").size(),
                         "\"Incompatible\" = \"" + second_id + "\"");
        std::istringstream conflict_in(conflict);
        THROWS(read_graph(conflict_in, format<CLegacyText>(), c));
        // Different serialized names are independent even when their unknown
        // properties and compiled placeholders would otherwise be identical.
        auto independent = population;
        auto first_name = independent.find("Future Unknown");
        auto second_name = independent.find("Future Unknown", first_name + 14);
        CHECK(second_name != std::string::npos);
        independent.replace(second_name, 14, "Different Unknown");
        std::istringstream independent_in(independent);
        auto independent_graph = read_graph(independent_in, format<CLegacyText>(), c);
        auto& independent_world = dynamic_cast<World&>(independent_graph.root());
        CHECK(dynamic_cast<UnknownBehavior*>(independent_world.broad.get()));
        CHECK(dynamic_cast<CUnknownObject*>(independent_world.second.get()));
        // Independently authored records. Only the first Future instance has
        // a restrictive incoming pointer. The second Future instance exposes
        // a previously undiscoverable typed reference to a third class.
        const std::string transitive = R"({
  "Classes" = [4;"World";"Future Unknown";"Future Unknown";"Leaf Unknown";];
  "Objects" = [4;
    {"Broad" = "2";"Second" = "3";"Narrow" = [1;[1;"2";];];"Incompatible" = "";};
    {"Rank" = 7;"Peer" = "";};
    {"Rank" = 9;"Peer" = "4";};
    {"Rank" = 11;"Peer" = "";};];
})";
        std::istringstream transitive_in(transitive);
        auto transitive_graph = read_graph(transitive_in, format<CLegacyText>(), c);
        auto& transitive_world = dynamic_cast<World&>(transitive_graph.root());
        auto& transitive_second = dynamic_cast<UnknownBehavior&>(*transitive_world.second);
        CHECK(transitive_second.rank == 9);
        CHECK(transitive_second.peer.lock() == transitive_graph.shared_at(3));
        CHECK(dynamic_cast<UnknownBehavior&>(transitive_graph.at(3)).rank == 11);
        // The same fixed-point operation must work with nonsequential IDs.
        const std::string addressed = R"({
  "Classes" = [4;"World";"Future Unknown";"Future Unknown";"Leaf Unknown";];
  "Identities" = [4;100;400;250;77;];
  "Objects" = [4;
    {"Broad" = 400;"Second" = 250;"Narrow" = [1;[1;400;];];"Incompatible" = 0;};
    {"Rank" = 7;"Peer" = 0;};
    {"Rank" = 9;"Peer" = 77;};
    {"Rank" = 11;"Peer" = 0;};];
})";
        auto address_context = c;
        address_context.object_identity = ObjectIdentityEncoding::ADDRESS32;
        std::istringstream addressed_in(addressed);
        auto addressed_graph = read_graph(addressed_in, format<CLegacyText>(), address_context);
        auto& addressed_world = dynamic_cast<World&>(addressed_graph.root());
        CHECK(addressed_graph.identity(3) == "77");
        CHECK(dynamic_cast<UnknownBehavior&>(*addressed_world.second).peer.lock() ==
              addressed_graph.shared_at(3));
        // A root hint is a lower bound on the entire unresolved population.
        const std::string rooted = R"({
  "Classes" = [2;"Future Unknown";"Future Unknown";];
  "Objects" = [2;{"Rank" = 4;"Peer" = "2";};{"Rank" = 5;"Peer" = "";};];
})";
        auto root_context = c;
        root_context.unknown_root_base = &Behavior::static_class_info();
        std::istringstream rooted_in(rooted);
        auto rooted_graph = read_graph(rooted_in, format<CLegacyText>(), root_context);
        CHECK(dynamic_cast<UnknownBehavior&>(rooted_graph.root()).peer.lock() ==
              rooted_graph.shared_at(1));
        std::cout << "unknown type inference PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
