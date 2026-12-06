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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        CHECK(caught_bool);                                                                             \
    } while (false)
struct CFragile {
    int m_value = 1;
    CFragile() = default;
    explicit CFragile(int n) : m_value(n) {}
    CFragile(const CFragile&) = default;
    CFragile& operator=(const CFragile& r) {
        m_value = r.m_value;
        if (m_value == 13)
            throw std::runtime_error("assignment failed");
        return *this;
    }
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CFragile, F> {
    static void write(std::ostream& s, const CFragile& v, const CContext& c) {
        CCodec<int, F>::write(s, v.m_value, c);
    }
    static CFragile read(std::istream& s, const CContext& c) {
        return CFragile{CCodec<int, F>::read(s, c)};
    }
};
} // namespace lo6rs::serialization
struct CFragileNode : CObject {
    CFragile m_data;
    LO6RS_DECLARE_CLASS(CFragileNode, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CFragileNode, "FragileNode", "Fragile Node") LO6RS_PROPERTY_NAMED(m_data, "data", "Data", value_type<CFragile>());
LO6RS_END_CLASS()
struct CTestNode : CObject {
    int m_health = 75;
    CTestNode* m_pOther = nullptr;
    std::array<int, 2> m_scores{1, 2};
    int increment(int x) {
        return m_health += x;
    }
    LO6RS_DECLARE_CLASS(CTestNode, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CTestNode, CUnknownNode, "UnknownNode", "Unknown Node")
LO6RS_BEGIN_CLASS_NAMED(CTestNode, "Node", "Node")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY_NAMED(m_pOther, "other", "Other", object_pointer_type<CTestNode>());
LO6RS_PROPERTY_NAMED(m_scores, "scores", "Scores", array_type<int, 2>(integer_type<int>(0, 10)));
LO6RS_METHOD(increment, "Increment", integer_type<int>(), integer_type<int>());
LO6RS_END_CLASS()
struct CTestBackend : CBackend {
    std::vector<std::string> m_names;
    void present(CSession& s) override {
        for (auto& p : s.fields())
            m_names.emplace_back(p.m_name.m_human);
        s.edit("health", memory::any(90));
    }
};
int main() {
    try {
        CTestNode a, b;
        a.m_pOther = &b;
        b.m_pOther = &a;
        CSession s;
        s.select(a);
        s.bind("a", a);
        s.bind("b", b);
        CTestBackend backend;
        s.present(backend);
        CHECK(backend.m_names == std::vector<std::string>({"Health", "Other", "Scores"}));
        CHECK(a.m_health == 90);
        THROWS(s.edit("health", memory::any(101)));
        CHECK(a.m_health == 90);
        CHECK(s.undo());
        CHECK(a.m_health == 75);
        CHECK(s.redo());
        CHECK(a.m_health == 90);
        s.editText("health", "80");
        CHECK(a.m_health == 80);
        THROWS(s.editText("health", "10 trailing"));
        CHECK(a.m_health == 80);
        s.editElement("scores", 1, memory::any(7));
        CHECK(a.m_scores[1] == 7);
        THROWS(s.editElement("scores", 0, memory::any(11)));
        CHECK(s.undo());
        CHECK(a.m_scores[1] == 2);
        s.follow("other");
        CHECK(&s.selected() == &b);
        s.follow("other");
        CHECK(&s.selected() == &a);
        CHECK(s.back());
        CHECK(&s.selected() == &b);
        CHECK(memory::any_cast<int>(s.invoke("increment", {5})) == 80);
        CCommandModel model(s);
        CHECK(model.execute("set health 81").m_bKeepOpen);
        CHECK(b.m_health == 81);
        CHECK(model.execute("call increment 2").m_message == "83");
        CHECK(b.m_health == 83);
        CHECK(model.execute("list").m_bKeepOpen);
        CHECK(!model.execute("quit").m_bKeepOpen);
        CHECK(s.create("Node", "created").classInfo().name().m_programmatic == "Node");
        CHECK(s.selected().classInfo().name().m_human == "Node");
        CHECK(s.objectNames().size() == 3);
        std::istringstream input("set health 25\nundo\nredo\nquit\n");
        std::ostringstream output;
        CStreamBackend stream(input, output);
        s.present(stream);
        CHECK(static_cast<CTestNode&>(s.selected()).m_health == 25);
        CHECK(output.str().find("Health") != std::string::npos);
        auto dying_ptr = std::make_unique<CTestNode>();
        s.select(*dying_ptr);
        s.edit("health", memory::any(10));
        dying_ptr.reset();
        THROWS(s.selected());
        THROWS(s.undo());
        CFragileNode fragile;
        CSession fs;
        fs.select(fragile);
        THROWS(fs.edit("data", CFragile{13}));
        CHECK(fragile.m_data.m_value == 1);
        CHECK(!fs.undo());
        fs.edit("data", CFragile{4});
        CHECK(fragile.m_data.m_value == 4);
        CHECK(fs.undo());
        CHECK(fragile.m_data.m_value == 1);
        std::cout << "editor: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
