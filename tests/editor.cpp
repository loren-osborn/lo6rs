#include <lo6rs/editor.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::editor;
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
struct Fragile {
    int value = 1;
    Fragile() = default;
    explicit Fragile(int n) : value(n) {}
    Fragile(const Fragile&) = default;
    Fragile& operator=(const Fragile& r) {
        value = r.value;
        if (value == 13)
            throw std::runtime_error("assignment failed");
        return *this;
    }
};
namespace lo6rs::serialization {
template <class F> struct CCodec<Fragile, F> {
    static void write(std::ostream& s, const Fragile& v, const CContext& c) {
        CCodec<int, F>::write(s, v.value, c);
    }
    static Fragile read(std::istream& s, const CContext& c) {
        return Fragile{CCodec<int, F>::read(s, c)};
    }
};
} // namespace lo6rs::serialization
struct FragileNode : CObject {
    Fragile data;
    LO6RS_DECLARE_CLASS(FragileNode, CObject);
};
LO6RS_BEGIN_CLASS(FragileNode, "Fragile Node") LO6RS_PROPERTY(data, "Data", value_type<Fragile>());
LO6RS_END_CLASS()
struct Node : CObject {
    int health = 75;
    Node* other = nullptr;
    std::array<int, 2> scores{1, 2};
    int increment(int x) {
        return health += x;
    }
    LO6RS_DECLARE_CLASS(Node, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Node, UnknownNode, "Unknown Node")
LO6RS_BEGIN_CLASS(Node, "Node")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY(other, "Other", object_pointer_type<Node>());
LO6RS_PROPERTY(scores, "Scores", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_METHOD(increment, "Increment", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct TestBackend : CBackend {
    std::vector<std::string> names;
    void present(CSession& s) override {
        for (auto& p : s.fields())
            names.emplace_back(p.m_name.m_human);
        s.edit("health", memory::any(90));
    }
};
int main() {
    try {
        Node a, b;
        a.other = &b;
        b.other = &a;
        CSession s;
        s.select(a);
        s.bind("a", a);
        s.bind("b", b);
        TestBackend backend;
        s.present(backend);
        CHECK(backend.names == std::vector<std::string>({"Health", "Other", "Scores"}));
        CHECK(a.health == 90);
        THROWS(s.edit("health", memory::any(101)));
        CHECK(a.health == 90);
        CHECK(s.undo());
        CHECK(a.health == 75);
        CHECK(s.redo());
        CHECK(a.health == 90);
        s.editText("health", "80");
        CHECK(a.health == 80);
        THROWS(s.editText("health", "10 trailing"));
        CHECK(a.health == 80);
        s.editElement("scores", 1, memory::any(7));
        CHECK(a.scores[1] == 7);
        THROWS(s.editElement("scores", 0, memory::any(11)));
        CHECK(s.undo());
        CHECK(a.scores[1] == 2);
        s.follow("other");
        CHECK(&s.selected() == &b);
        s.follow("other");
        CHECK(&s.selected() == &a);
        CHECK(s.back());
        CHECK(&s.selected() == &b);
        CHECK(memory::any_cast<int>(s.invoke("increment", {5})) == 80);
        CCommandModel model(s);
        CHECK(model.execute("set health 81").m_keepOpen);
        CHECK(b.health == 81);
        CHECK(model.execute("call increment 2").m_message == "83");
        CHECK(b.health == 83);
        CHECK(model.execute("list").m_keepOpen);
        CHECK(!model.execute("quit").m_keepOpen);
        CHECK(s.create("Node", "created").classInfo().name().m_programmatic == "Node");
        CHECK(s.selected().classInfo().name().m_human == "Node");
        CHECK(s.objectNames().size() == 3);
        std::istringstream input("set health 25\nundo\nredo\nquit\n");
        std::ostringstream output;
        CStreamBackend stream(input, output);
        s.present(stream);
        CHECK(static_cast<Node&>(s.selected()).health == 25);
        CHECK(output.str().find("Health") != std::string::npos);
        auto pDying = std::make_unique<Node>();
        s.select(*pDying);
        s.edit("health", memory::any(10));
        pDying.reset();
        THROWS(s.selected());
        THROWS(s.undo());
        FragileNode fragile;
        CSession fs;
        fs.select(fragile);
        THROWS(fs.edit("data", Fragile{13}));
        CHECK(fragile.data.value == 1);
        CHECK(!fs.undo());
        fs.edit("data", Fragile{4});
        CHECK(fragile.data.value == 4);
        CHECK(fs.undo());
        CHECK(fragile.data.value == 1);
        std::cout << "editor: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
