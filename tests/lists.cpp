#include <lo6rs/lists.hpp>
#include <lo6rs/serialization.hpp>
#include <iostream>
#include <sstream>

namespace lo6rs_test_lists {

using namespace lo6rs;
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
struct CModelTag {};
struct CSoundTag {};
using ModelId = CListIndex<CModelTag>;
using SoundId = CListIndex<CSoundTag>;
static_assert(!std::is_assignable_v<ModelId&, SoundId>);
static_assert(sizeof(ModelId) == sizeof(std::int32_t));
CList<std::string, CModelTag>& models() {
    static CList<std::string, CModelTag> list({"models", "Models"});
    return list;
}
struct CEntity : CObject {
    ModelId m_model;
    std::array<ModelId, 2> m_alternatives{};
    LO6RS_DECLARE_CLASS(CEntity, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEntity, "Entity", "Entity")
LO6RS_PROPERTY_NAMED(m_model, "model", "Model", list_item_type(&models, true));
LO6RS_PROPERTY_NAMED(m_alternatives, "alternatives", "Alternatives",
                     array_type<ModelId, 2>(list_item_type(&models, true)));
LO6RS_END_CLASS()
int run() {
    try {
        auto& list = models();
        auto tree = list.insert({"tree", "Tree"}, "mesh-tree");
        auto rock = list.insert({"rock", "Rock"}, "mesh-rock");
        LO6RS_TEST_CHECK(list.at(rock) == "mesh-rock");
        LO6RS_TEST_CHECK(list.find("tree") == tree);
        LO6RS_TEST_CHECK(list.size() == 2);
        LO6RS_TEST_CHECK(std::find(list_registry().begin(), list_registry().end(), &list) !=
                         list_registry().end());
        LO6RS_TEST_CHECK(class_list().findId("Entity") >= 0);
        LO6RS_TEST_CHECK(class_list().itemName(class_list().findId("Entity")).m_human == "Entity");
        LO6RS_TEST_CHECK(list_list().findId("models") >= 0);
        LO6RS_TEST_CHECK(list_list().itemName(list_list().findId("models")).m_human == "Models");
        LO6RS_TEST_CHECK(list_list().findId("lo6rs.classes") >= 0);
        LO6RS_TEST_CHECK(list_list().findId("lo6rs.lists") >= 0);
        CEntity e;
        e.m_model = rock;
        e.m_alternatives = {tree, rock};
        auto& p = e.GetClassInfo().property("model");
        LO6RS_TEST_CHECK(p.type().kind() == TypeKind::LIST_ITEM);
        LO6RS_TEST_CHECK(p.type().nullable());
        LO6RS_TEST_CHECK(p.type().targetList() == &list);
        LO6RS_TEST_CHECK(p.type().dereference(&e.m_model) == &list.at(rock));
        for (auto f_ptr : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, e, *f_ptr);
            CEntity dst;
            serialization::read_object(ss, dst, *f_ptr);
            LO6RS_TEST_CHECK(dst.m_model == rock);
            LO6RS_TEST_CHECK(dst.m_alternatives == e.m_alternatives);
            if (f_ptr->m_id == "text") {
                LO6RS_TEST_CHECK(ss.str().find("Rock") != std::string::npos);
                LO6RS_TEST_CHECK(ss.str().find("Tree") != std::string::npos);
            }
        }
        list.erase(tree);
        LO6RS_TEST_CHECK(!list.valid(tree));
        LO6RS_TEST_CHECK(list.at(rock) == "mesh-rock");
        auto next = list.insert({"new", "New"}, "mesh-new");
        LO6RS_TEST_CHECK(next != tree);
        LO6RS_TEST_CHECK(!list.valid(tree));
        LO6RS_TEST_THROWS(p.set(e, tree));
        LO6RS_TEST_THROWS(list.at(tree));
        LO6RS_TEST_THROWS(list.insert({"rock", "Duplicate"}, "x"));
        e.m_alternatives = {next, rock};
        std::stringstream ss;
        serialization::write_object(ss, e, serialization::format<serialization::CText>());
        LO6RS_TEST_CHECK(ss.str().find("New") != std::string::npos);
        LO6RS_TEST_CHECK(list.itemName(rock.value()).m_human == "Rock");
        std::cout << "lists: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_lists

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_lists::run();
}
#endif
