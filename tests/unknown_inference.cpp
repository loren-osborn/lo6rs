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
    LO6RS_DECLARE_CLASS(Behavior, CObject);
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
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(Future, "Future Known")
    LO6RS_PROPERTY(extra, "Extra", string_type());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Other")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(World, "World")
    LO6RS_PROPERTY(broad, "Broad", shared_object_type<CObject>());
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
        write_graph(ss, w, format<Text>());
        auto bytes = ss.str();
        auto name = bytes.find("Future Known");
        CHECK(name != std::string::npos);
        while (name != std::string::npos) {
            bytes.replace(name, 12, "Future Unknown");
            name = bytes.find("Future Known", name + 14);
        }
        Context c;
        c.unknown_classes = UnknownClassPolicy::preserve;
        std::istringstream in(bytes);
        auto graph = read_graph(in, format<Text>(), c);
        auto& out = dynamic_cast<World&>(graph.root());
        auto p = std::dynamic_pointer_cast<UnknownBehavior>(out.broad);
        CHECK(p && p->rank == 7 && p->generic_properties().size() == 1);
        CHECK(*out.narrow[0] == p && *out.narrow[1] == p);
        auto p2 = std::dynamic_pointer_cast<UnknownBehavior>(out.second);
        CHECK(p2 && p2->rank == 9 && p->peer.lock() == p2);
        std::stringstream again;
        write_graph(again, graph, format<Text>(), c);
        CHECK(again.str() == bytes);
        // Explicit hints may narrow the inferred target but cannot contradict it.
        auto wrong = c;
        wrong.unknown_base_for = [](std::string_view) { return &Other::static_class_info(); };
        std::istringstream wrong_hint(bytes);
        THROWS(read_graph(wrong_hint, format<Text>(), wrong));
        auto incompatible = bytes;
        auto pos = incompatible.find("\"Incompatible\" = \"\"");
        CHECK(pos != std::string::npos);
        incompatible.replace(pos, std::string("\"Incompatible\" = \"\"").size(),
                             "\"Incompatible\" = \"2\"");
        std::istringstream bad(incompatible);
        THROWS(read_graph(bad, format<Text>(), c));
        std::cout << "unknown type inference PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
