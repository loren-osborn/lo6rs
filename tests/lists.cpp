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
struct ModelTag {};
struct SoundTag {};
using ModelId = CListIndex<ModelTag>;
using SoundId = CListIndex<SoundTag>;
static_assert(!std::is_assignable_v<ModelId&, SoundId>);
static_assert(sizeof(ModelId) == sizeof(std::int32_t));
CList<std::string, ModelTag>& models() {
    static CList<std::string, ModelTag> list({"models", "Models"});
    return list;
}
struct Entity : CObject {
    ModelId model;
    std::array<ModelId, 2> alternatives{};
    LO6RS_DECLARE_CLASS(Entity, CObject);
};
LO6RS_BEGIN_CLASS(Entity, "Entity")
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
        CHECK(class_list().find_id("Entity") >= 0);
        CHECK(class_list().item_name(class_list().find_id("Entity")).human == "Entity");
        CHECK(list_list().find_id("models") >= 0);
        CHECK(list_list().item_name(list_list().find_id("models")).human == "Models");
        CHECK(list_list().find_id("lo6rs.classes") >= 0);
        CHECK(list_list().find_id("lo6rs.lists") >= 0);
        Entity e;
        e.model = rock;
        e.alternatives = {tree, rock};
        auto& p = e.class_info().property("model");
        CHECK(p.type().kind() == TypeKind::LIST_ITEM);
        CHECK(p.type().nullable());
        CHECK(p.type().target_list() == &list);
        CHECK(p.type().dereference(&e.model) == &list.at(rock));
        for (auto f : serialization::formats()) {
            std::stringstream ss;
            serialization::write_object(ss, e, *f);
            Entity dst;
            serialization::read_object(ss, dst, *f);
            CHECK(dst.model == rock);
            CHECK(dst.alternatives == e.alternatives);
            if (f->id == "text") {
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
        serialization::write_object(ss, e, serialization::format<serialization::Text>());
        CHECK(ss.str().find("New") != std::string::npos);
        CHECK(list.item_name(rock.value()).human == "Rock");
        std::cout << "lists: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
