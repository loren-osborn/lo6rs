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
        bool caught_bool = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught_bool = true;                                                                         \
        }                                                                                          \
        CHECK(caught_bool);                                                                             \
    } while (false)
struct CModelsTag {
    using Dependencies = CDependencies<>;
};
using Models = StaticResourceList<int, CModelsTag>;
Models& models() {
    static Models m({"models", "Models"});
    return m;
}
using Ref = CResourceIndex<models>;
class CCharacter : public CObject {
    Ref m_model;
    void onModelChanging(const Ref& r, int old, int next) {
        CHECK(r.index() == old);
        if (m_bReject)
            throw std::runtime_error("invalid animation");
        m_last = next;
        ++m_calls;
    }

public:
    int m_last = -1, m_calls = 0;
    bool m_bReject = false;
    void set(int i) {
        LO6RS_SET_RESOURCE_WITH_CALLBACK(m_model, i, onModelChanging);
    }
    int index() const {
        return m_model.index();
    }
    LO6RS_DECLARE_CLASS(CCharacter, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CCharacter, "Character", "Character")
LO6RS_RESOURCE_PROPERTY_NAMED_WITH_CALLBACK(m_model, "model", "Model", onModelChanging);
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
            CCharacter c;
            CHECK(m.count(0) == 1 && loads == 0);
            auto& p = c.classInfo().property("model");
            CHECK(p.type().targetList() == &m);
            p.set(c, Ref(1));
            CHECK(c.index() == 1 && c.m_calls == 1 && m.count(0) == 0 && m.count(1) == 1 &&
                  loads == 0);
            for (auto f_ptr : serialization::formats()) {
                std::stringstream s;
                serialization::write_object(s, c, *f_ptr);
                CCharacter copy;
                serialization::read_object(s, copy, *f_ptr);
                CHECK(copy.index() == 1 && copy.m_calls == 1 && loads == 0);
            }
            {
                editor::CSession edit;
                edit.select(c);
                CHECK(edit.listChoices("model").size() == 2);
                edit.chooseListItem("model", 0);
                CHECK(c.index() == 0 && c.m_calls == 2);
                CHECK(edit.undo() && c.index() == 1 && c.m_calls == 3);
                CHECK(edit.redo() && c.index() == 0 && c.m_calls == 4);
                c.m_bReject = true;
                THROWS(edit.chooseListItem("model", 1));
                CHECK(c.index() == 0 && c.m_calls == 4);
                c.m_bReject = false;
                CHECK(m.count(1) > 0);
                edit.clearHistory();
                CHECK(!edit.undo() && !edit.redo() && m.count(0) == 1 && m.count(1) == 0);
            }
            CHECK(m.count(0) == 1 && m.count(1) == 0);
            c.set(1);
            CHECK(c.m_calls == 5 && loads == 0);
        }
        {
            CCharacter c;
            editor::CSession edit(editor::HistoryRetention::DISCARD);
            edit.select(c);
            edit.chooseListItem("model", 1);
            CHECK(m.count(0) == 0 && m.count(1) == 1 && !edit.undo());
            edit.transaction([&](editor::CSession& e) { e.chooseListItem("model", 0); });
            CHECK(m.count(0) == 1 && m.count(1) == 0 && !edit.redo());
            bool reached_abort_bool = false;
            THROWS(edit.transaction([&](editor::CSession& e) {
                e.chooseListItem("model", 1);
                // The rollback snapshot temporarily retains the old asset.
                CHECK(m.count(0) > 0 && m.count(1) > 0);
                reached_abort_bool = true;
                throw std::runtime_error("abort");
            }));
            CHECK(reached_abort_bool);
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
