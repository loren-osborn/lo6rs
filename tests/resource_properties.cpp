#include <lo6rs/lo6rs.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::resources;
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
struct ModelsTag {
    using dependencies = Dependencies<>;
};
using Models = StaticResourceList<int, ModelsTag>;
Models& models() {
    static Models m({"models", "Models"});
    return m;
}
using Ref = ResourceIndex<models>;
class Character : public CObject {
    Ref model;
    void on_model_changing(const Ref& r, int old, int next) {
        CHECK(r.index() == old);
        if (reject)
            throw std::runtime_error("invalid animation");
        last = next;
        ++calls;
    }

public:
    int last = -1, calls = 0;
    bool reject = false;
    void set(int i) {
        LO6RS_SET_RESOURCE(model, i);
    }
    int index() const {
        return model.index();
    }
    LO6RS_DECLARE_CLASS(Character, CObject);
};
LO6RS_BEGIN_CLASS(Character, "Character")
LO6RS_RESOURCE_PROPERTY(model, "Model");
LO6RS_END_CLASS()
int main() {
    try {
        int loads = 0;
        auto& m = models();
        m.append({"none", "!None"}, [&] {
            ++loads;
            return std::make_unique<int>(0);
        });
        m.append({"clown", "Clown"}, [&] {
            ++loads;
            return std::make_unique<int>(1);
        });
        m.seal();
        CHECK(std::find(list_registry().begin(), list_registry().end(),
                        static_cast<const CListBase*>(&m)) != list_registry().end());
        {
            Character c;
            CHECK(m.count(0) == 1 && loads == 0);
            auto& p = c.class_info().property("model");
            CHECK(p.type().target_list() == &m);
            p.set(c, Ref(1));
            CHECK(c.index() == 1 && c.calls == 1 && m.count(0) == 0 && m.count(1) == 1 &&
                  loads == 0);
            for (auto f : serialization::formats()) {
                std::stringstream s;
                serialization::write_object(s, c, *f);
                Character copy;
                serialization::read_object(s, copy, *f);
                CHECK(copy.index() == 1 && copy.calls == 1 && loads == 0);
            }
            {
                editor::Session edit;
                edit.select(c);
                CHECK(edit.list_choices("model").size() == 2);
                edit.choose_list_item("model", 0);
                CHECK(c.index() == 0 && c.calls == 2);
                CHECK(edit.undo() && c.index() == 1 && c.calls == 3);
                CHECK(edit.redo() && c.index() == 0 && c.calls == 4);
                c.reject = true;
                THROWS(edit.choose_list_item("model", 1));
                CHECK(c.index() == 0 && c.calls == 4);
                c.reject = false;
                CHECK(m.count(1) > 0);
                edit.clear_history();
                CHECK(!edit.undo() && !edit.redo() && m.count(0) == 1 && m.count(1) == 0);
            }
            CHECK(m.count(0) == 1 && m.count(1) == 0);
            c.set(1);
            CHECK(c.calls == 5 && loads == 0);
        }
        {
            Character c;
            editor::Session edit(editor::HistoryRetention::discard);
            edit.select(c);
            edit.choose_list_item("model", 1);
            CHECK(m.count(0) == 0 && m.count(1) == 1 && !edit.undo());
            edit.transaction([&](editor::Session& e) {
                e.choose_list_item("model", 0);
            });
            CHECK(m.count(0) == 1 && m.count(1) == 0 && !edit.redo());
            bool reached_abort = false;
            THROWS(edit.transaction([&](editor::Session& e) {
                e.choose_list_item("model", 1);
                // The rollback snapshot temporarily retains the old asset.
                CHECK(m.count(0) > 0 && m.count(1) > 0);
                reached_abort = true;
                throw std::runtime_error("abort");
            }));
            CHECK(reached_abort);
            CHECK(c.index() == 0 && m.count(0) == 1 && m.count(1) == 0);
            CHECK(loads == 0 && !edit.undo() && !edit.redo());
        }
        CHECK(m.count(0) == 0 && m.count(1) == 0 && loads == 0);
        std::cout << "resource properties PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
