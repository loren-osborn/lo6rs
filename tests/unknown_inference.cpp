#include <lo6rs/lo6rs.hpp>
#include <iostream>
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
        } catch (const CLegacyException&) {                                                                  \
            caught_bool = true;                                                                    \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught_bool);                                                             \
    } while (false)
struct CBehavior : CObject {
    int m_rank = 1;
    std::weak_ptr<CBehavior> m_pPeer;
    virtual int score() const = 0;
    LO6RS_DECLARE_CLASS_CUSTOM_BRIDGES(CBehavior, CObject);
};
struct CUnknownBehavior : CBehavior {
    int score() const override {
        return -1;
    }
    LO6RS_DECLARE_CLASS(CUnknownBehavior, CBehavior);
};
struct CFuture : CBehavior {
    std::string m_extra = "extra";
    int score() const override {
        return m_rank;
    }
    LO6RS_DECLARE_CLASS(CFuture, CBehavior);
};
struct COther : CObject {
    LO6RS_DECLARE_CLASS(COther, CObject);
};
struct CWorld : CObject {
    std::shared_ptr<CObject> m_pBroad, m_pSecond;
    std::vector<std::optional<std::shared_ptr<CBehavior>>> m_narrow;
    std::shared_ptr<COther> m_pIncompatible;
    LO6RS_DECLARE_CLASS(CWorld, CObject);
};
LO6RS_REGISTER_UNKNOWN(CBehavior, CUnknownBehavior)
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(COther, CUnknownOther, "UnknownOther", "Unknown Other")
LO6RS_BEGIN_CLASS_NAMED(CBehavior, "Behavior", "Behavior")
LO6RS_PROPERTY_NAMED(m_rank, "rank", "Rank", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_pPeer, "peer", "Peer", weak_object_type<CBehavior>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBehavior, "UnknownBehavior", "Unknown Behavior")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CFuture, "Future", "Future Known")
LO6RS_PROPERTY_NAMED(m_extra, "extra", "Extra", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CWorld, "World", "World")
LO6RS_PROPERTY_NAMED(m_pBroad, "broad", "Broad", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pSecond, "second", "Second", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_narrow, "narrow", "Narrow",
                     sequence_type<std::optional<std::shared_ptr<CBehavior>>>(
                         optional_type(shared_object_type<CBehavior>())));
LO6RS_PROPERTY_NAMED(m_pIncompatible, "incompatible", "Incompatible", shared_object_type<COther>());
LO6RS_END_CLASS()
int main() {
    try {
        CWorld w;
        auto b_ptr = std::make_shared<CFuture>();
        b_ptr->m_rank = 7;
        auto b2_ptr = std::make_shared<CFuture>();
        b2_ptr->m_rank = 9;
        b_ptr->m_pPeer = b2_ptr;
        w.m_pBroad = b_ptr;
        w.m_pSecond = b2_ptr;
        w.m_narrow = {b_ptr, b_ptr};
        std::stringstream ss;
        write_graph(ss, w, format<CLegacyText>());
        auto bytes = ss.str();
        auto name = bytes.find("Future Known");
        LO6RS_TEST_CHECK(name != std::string::npos);
        while (name != std::string::npos) {
            bytes.replace(name, 12, "Future Unknown");
            name = bytes.find("Future Known", name + 14);
        }
        CContext c;
        c.policy().m_unknownClasses = UnknownClassPolicy::PRESERVE;
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<CLegacyText>(), c);
        auto& out = dynamic_cast<CWorld&>(graph.root());
        auto behavior_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(out.m_pBroad);
        LO6RS_TEST_CHECK(behavior_ptr && behavior_ptr->m_rank == 7 &&
                         behavior_ptr->genericProperties().size() == 1);
        LO6RS_TEST_CHECK(*out.m_narrow[0] == behavior_ptr && *out.m_narrow[1] == behavior_ptr);
        auto p2_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(out.m_pSecond);
        LO6RS_TEST_CHECK(p2_ptr && p2_ptr->m_rank == 9 && behavior_ptr->m_pPeer.lock() == p2_ptr);
        std::stringstream again;
        write_graph(again, graph, format<CLegacyText>(), c);
        LO6RS_TEST_CHECK(again.str() == bytes);
        // Explicit hints may narrow the inferred target but cannot contradict it.
        auto wrong = c;
        wrong.policy().m_unknownBaseFor = [](std::string_view) {
            return &COther::GetStaticClassInfo();
        };
        std::istringstream wrong_hint(bytes);
        LO6RS_TEST_THROWS(read_graph(wrong_hint, format<CLegacyText>(), wrong));
        auto incompatible = bytes;
        auto pos = incompatible.find("\"Incompatible\" = \"\"");
        LO6RS_TEST_CHECK(pos != std::string::npos);
        incompatible.replace(pos, std::string("\"Incompatible\" = \"\"").size(),
                             "\"Incompatible\" = \"2\"");
        std::istringstream bad(incompatible);
        LO6RS_TEST_THROWS(read_graph(bad, format<CLegacyText>(), c));
        // The second instance is referenced ONLY through CObject, not by any
        // Behavior pointer. The common serialized class name must nevertheless
        // narrow both instances before either placeholder is constructed.
        b_ptr->m_pPeer.reset();
        std::ostringstream population_stream;
        write_graph(population_stream, w, format<CLegacyText>());
        auto population = population_stream.str();
        for (auto at = population.find("Future Known"); at != std::string::npos;
             at = population.find("Future Known", at + 14))
            population.replace(at, 12, "Future Unknown");
        std::istringstream population_in(population);
        auto population_graph = read_graph(population_in, format<CLegacyText>(), c);
        auto& population_world = dynamic_cast<CWorld&>(population_graph.root());
        auto second_ptr = std::dynamic_pointer_cast<CUnknownBehavior>(population_world.m_pSecond);
        LO6RS_TEST_CHECK(second_ptr && second_ptr->m_rank == 9 &&
                         second_ptr != population_world.m_pBroad);
        LO6RS_TEST_CHECK(second_ptr->genericProperties().size() == 1);
        std::ostringstream population_out;
        write_graph(population_out, population_graph, format<CLegacyText>(), c);
        LO6RS_TEST_CHECK(population_out.str() == population);
        // Contradictory constraints on different objects of one class are errors.
        auto conflict = population;
        pos = conflict.find("\"Incompatible\" = \"\"");
        LO6RS_TEST_CHECK(pos != std::string::npos);
        std::string second_id;
        for (std::size_t i = 0; i < population_graph.size(); ++i)
            if (&population_graph.at(i) == second_ptr.get())
                second_id = population_graph.identity(i);
        LO6RS_TEST_CHECK(!second_id.empty());
        conflict.replace(pos, std::string("\"Incompatible\" = \"\"").size(),
                         "\"Incompatible\" = \"" + second_id + "\"");
        std::istringstream conflict_in(conflict);
        LO6RS_TEST_THROWS(read_graph(conflict_in, format<CLegacyText>(), c));
        // Different serialized names are independent even when their unknown
        // properties and compiled placeholders would otherwise be identical.
        auto independent = population;
        auto first_name = independent.find("Future Unknown");
        auto second_name = independent.find("Future Unknown", first_name + 14);
        LO6RS_TEST_CHECK(second_name != std::string::npos);
        independent.replace(second_name, 14, "Different Unknown");
        std::istringstream independent_in(independent);
        auto independent_graph = read_graph(independent_in, format<CLegacyText>(), c);
        auto& independent_world = dynamic_cast<CWorld&>(independent_graph.root());
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownBehavior*>(independent_world.m_pBroad.get()));
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownObject*>(independent_world.m_pSecond.get()));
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
        auto& transitive_world = dynamic_cast<CWorld&>(transitive_graph.root());
        auto& transitive_second = dynamic_cast<CUnknownBehavior&>(*transitive_world.m_pSecond);
        LO6RS_TEST_CHECK(transitive_second.m_rank == 9);
        LO6RS_TEST_CHECK(transitive_second.m_pPeer.lock() == transitive_graph.sharedAt(3));
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownBehavior&>(transitive_graph.at(3)).m_rank == 11);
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
        address_context.identityEncoding() = ObjectIdentityEncoding::ADDRESS32;
        std::istringstream addressed_in(addressed);
        auto addressed_graph = read_graph(addressed_in, format<CLegacyText>(), address_context);
        auto& addressed_world = dynamic_cast<CWorld&>(addressed_graph.root());
        LO6RS_TEST_CHECK(addressed_graph.identity(3) == "77");
        LO6RS_TEST_CHECK(
            dynamic_cast<CUnknownBehavior&>(*addressed_world.m_pSecond).m_pPeer.lock() ==
            addressed_graph.sharedAt(3));
        // A root hint is a lower bound on the entire unresolved population.
        const std::string rooted = R"({
  "Classes" = [2;"Future Unknown";"Future Unknown";];
  "Objects" = [2;{"Rank" = 4;"Peer" = "2";};{"Rank" = 5;"Peer" = "";};];
})";
        auto root_context = c;
        root_context.policy().m_unknownRootBase = CClassReference(&CBehavior::GetStaticClassInfo);
        std::istringstream rooted_in(rooted);
        auto rooted_graph = read_graph(rooted_in, format<CLegacyText>(), root_context);
        LO6RS_TEST_CHECK(dynamic_cast<CUnknownBehavior&>(rooted_graph.root()).m_pPeer.lock() ==
                         rooted_graph.sharedAt(1));
        std::cout << "unknown type inference PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
