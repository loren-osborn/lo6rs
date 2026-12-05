#include <lo6rs/lists.hpp>
#include <lo6rs/serialization.hpp>
#include <iostream>
#include <sstream>
using namespace lo6rs;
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
    ModelId model;
    std::array<ModelId, 2> alternatives{};
    LO6RS_DECLARE_CLASS(CEntity, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CEntity, "Entity", "Entity")
LO6RS_PROPERTY(model, "Model", list_item_type(&models, true));
LO6RS_PROPERTY(alternatives, "Alternatives", array_type<ModelId, 2>(list_item_type(&models, true)));
LO6RS_END_CLASS()
int main() {
    try {
        auto& list = models();
        auto tree = list.insert({"tree", "Tree"}, "mesh-tree");
        auto rock = list.insert({"rock", "Rock"}, "mesh-rock");
        CHECK(list.at(rock) == "mesh-rock");
        CHECK(list.find("tree") == tree);
        CHECK(list.size() == 2);
        CHECK(std::find(list_registry().begin(), list_registry().end(), &list) !=
              list_registry().end());
        CHECK(class_list().findId("Entity") >= 0);
        CHECK(class_list().itemName(class_list().findId("Entity")).m_human == "Entity");
        CHECK(list_list().findId("models") >= 0);
        CHECK(list_list().itemName(list_list().findId("models")).m_human == "Models");
        CHECK(list_list().findId("lo6rs.classes") >= 0);
        CHECK(list_list().findId("lo6rs.lists") >= 0);
        CEntity e;
        e.model = rock;
        e.alternatives = {tree, rock};
        auto& p = e.classInfo().property("model");
        CHECK(p.type().kind() == TypeKind::LIST_ITEM);
        CHECK(p.type().nullable());
        CHECK(p.type().targetList() == &list);
        CHECK(p.type().dereference(&e.model) == &list.at(rock));
        for (auto f : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, e, *f);
            CEntity dst;
            serialization::read_object(ss, dst, *f);
            CHECK(dst.model == rock);
            CHECK(dst.alternatives == e.alternatives);
            if (f->m_id == "text") {
                CHECK(ss.str().find("Rock") != std::string::npos);
                CHECK(ss.str().find("Tree") != std::string::npos);
            }
        }
        list.erase(tree);
        CHECK(!list.valid(tree));
        CHECK(list.at(rock) == "mesh-rock");
        auto next = list.insert({"new", "New"}, "mesh-new");
        CHECK(next != tree);
        CHECK(!list.valid(tree));
        THROWS(p.set(e, tree));
        THROWS(list.at(tree));
        THROWS(list.insert({"rock", "Duplicate"}, "x"));
        e.alternatives = {next, rock};
        std::stringstream ss;
        serialization::write_object(ss, e, serialization::format<serialization::CText>());
        CHECK(ss.str().find("New") != std::string::npos);
        CHECK(list.itemName(rock.value()).m_human == "Rock");
        std::cout << "lists: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
