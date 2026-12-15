#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_resource_properties {
using namespace lo6rs;
using namespace lo6rs::resources;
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
        LO6RS_TEST_CHECK(r.index() == old);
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
int run() {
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
        LO6RS_TEST_CHECK(std::find(list_registry().begin(), list_registry().end(),
                                   static_cast<const CListBase*>(&m)) != list_registry().end());
        {
            CCharacter c;
            LO6RS_TEST_CHECK(m.count(0) == 1 && loads == 0);
            auto& p = c.GetClassInfo().property("model");
            LO6RS_TEST_CHECK(p.type().targetList() == &m);
            p.set(c, Ref(1));
            LO6RS_TEST_CHECK(c.index() == 1 && c.m_calls == 1 && m.count(0) == 0 &&
                             m.count(1) == 1 && loads == 0);
            for (auto f_ptr : serialization::formats()) {
                std::stringstream s;
                serialization::write_object(s, c, *f_ptr);
                CCharacter copy;
                serialization::read_object(s, copy, *f_ptr);
                LO6RS_TEST_CHECK(copy.index() == 1 && copy.m_calls == 1 && loads == 0);
                // A rejected deserialization must not leak the staged resource or
                // replace the destination's existing reference.
                CCharacter rejected;
                rejected.m_bReject = true;
                const auto zero_count = m.count(0);
                const auto one_count = m.count(1);
                std::stringstream retry(s.str());
                LO6RS_TEST_THROWS(serialization::read_object(retry, rejected, *f_ptr));
                LO6RS_TEST_CHECK(rejected.index() == 0 && rejected.m_calls == 0 &&
                                 m.count(0) == zero_count && m.count(1) == one_count && loads == 0);
                rejected.m_bReject = false;
                std::stringstream accepted(s.str());
                serialization::read_object(accepted, rejected, *f_ptr);
                LO6RS_TEST_CHECK(rejected.index() == 1 && rejected.m_calls == 1 &&
                                 m.count(0) == zero_count - 1 && m.count(1) == one_count + 1 &&
                                 loads == 0);
            }
            {
                editor::CSession edit;
                edit.select(c);
                LO6RS_TEST_CHECK(edit.listChoices("model").size() == 2);
                edit.chooseListItem("model", 0);
                LO6RS_TEST_CHECK(c.index() == 0 && c.m_calls == 2);
                LO6RS_TEST_CHECK(edit.undo() && c.index() == 1 && c.m_calls == 3);
                LO6RS_TEST_CHECK(edit.redo() && c.index() == 0 && c.m_calls == 4);
                c.m_bReject = true;
                LO6RS_TEST_THROWS(edit.chooseListItem("model", 1));
                LO6RS_TEST_CHECK(c.index() == 0 && c.m_calls == 4);
                c.m_bReject = false;
                LO6RS_TEST_CHECK(m.count(1) > 0);
                edit.clearHistory();
                LO6RS_TEST_CHECK(!edit.undo() && !edit.redo() && m.count(0) == 1 &&
                                 m.count(1) == 0);
            }
            LO6RS_TEST_CHECK(m.count(0) == 1 && m.count(1) == 0);
            c.set(1);
            LO6RS_TEST_CHECK(c.m_calls == 5 && loads == 0);
        }
        {
            CCharacter c;
            editor::CSession edit(editor::HistoryRetention::DISCARD);
            edit.select(c);
            edit.chooseListItem("model", 1);
            LO6RS_TEST_CHECK(m.count(0) == 0 && m.count(1) == 1 && !edit.undo());
            edit.transaction([&](editor::CSession& e) { e.chooseListItem("model", 0); });
            LO6RS_TEST_CHECK(m.count(0) == 1 && m.count(1) == 0 && !edit.redo());
            bool reached_abort_bool = false;
            LO6RS_TEST_THROWS(edit.transaction([&](editor::CSession& e) {
                e.chooseListItem("model", 1);
                // The rollback snapshot temporarily retains the old asset.
                LO6RS_TEST_CHECK(m.count(0) > 0 && m.count(1) > 0);
                reached_abort_bool = true;
                throw std::runtime_error("abort");
            }));
            LO6RS_TEST_CHECK(reached_abort_bool);
            LO6RS_TEST_CHECK(c.index() == 0 && m.count(0) == 1 && m.count(1) == 0);
            LO6RS_TEST_CHECK(loads == 0 && !edit.undo() && !edit.redo());
        }
        LO6RS_TEST_CHECK(m.count(0) == 0 && m.count(1) == 0 && loads == 0);
        std::cout << "resource properties PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_resource_properties

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_resource_properties::run();
}
#endif
