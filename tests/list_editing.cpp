#include <lo6rs/lo6rs.hpp>
#include <iostream>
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
struct Tag {};
using Index = CListIndex<Tag>;
CList<int, Tag>& catalog() {
    static CList<int, Tag> list({"catalog", "Catalog"}, integer_type<int>(0, 10));
    return list;
}
struct Actor : CObject {
    Index item;
    Actor* peer = nullptr;
    const Actor* readonly = nullptr;
    int health = 3;
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Derived : Actor {
    LO6RS_DECLARE_CLASS(Derived, Actor);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Actor, UnknownActor, "Unknown Actor")
LO6RS_BEGIN_CLASS(Actor, "Actor")
LO6RS_PROPERTY(item, "Item", list_item_type(&catalog));
LO6RS_PROPERTY(peer, "Peer", object_pointer_type<Actor>());
LO6RS_PROPERTY(readonly, "Read Only", object_pointer_type<const Actor>());
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 10));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Derived, "Derived")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS(Other, "Other") LO6RS_END_CLASS() int main() {
    try {
        auto& list = catalog();
        CListBase& generic = list;
        CHECK(generic.editable());
        auto x = generic.insertValue({"one", "One"}, memory::any(1));
        auto y = generic.insertValue({"two", "Two"}, memory::any(2));
        CHECK(memory::any_cast<int>(generic.copyItem(x)) == 1);
        generic.assignItem(x, 5);
        CHECK(list.at(Index{x}) == 5);
        THROWS(generic.assignItem(x, 11));
        THROWS(generic.insertValue({"one", "Other"}, 2));
        CHECK(generic.size() == 2);
        generic.eraseId(y);
        THROWS(generic.copyItem(y));
        CHECK(!class_list().editable());
        Actor a;
        Derived d;
        Other o;
        const Actor c;
        editor::CSession s;
        s.bind("a", a);
        s.bind("d", d);
        s.bind("o", o);
        s.bind("c", c);
        s.select(a);
        auto choices = s.listChoices("item");
        CHECK(choices.size() == 1 && choices.front().first == x);
        s.chooseListItem("item", x);
        CHECK(a.item == Index{x});
        THROWS(s.chooseListItem("item", y));
        CHECK(s.undo());
        CHECK(a.item.is_null());
        CHECK(s.redo());
        CHECK(s.objectChoices("peer") == std::vector<std::string>({"a", "d"}));
        CHECK(s.objectChoices("readonly") == std::vector<std::string>({"a", "c", "d"}));
        s.chooseObject("peer", "d");
        CHECK(a.peer == &d);
        THROWS(s.chooseObject("peer", "c"));
        THROWS(s.chooseObject("peer", "o"));
        s.chooseObject("readonly", "c");
        CHECK(a.readonly == &c);
        auto& copy = dynamic_cast<Actor&>(s.duplicate("copy"));
        CHECK(&copy != &a && copy.item == a.item && copy.peer == &d && copy.readonly == &c);
        THROWS(s.duplicate("copy"));
        CHECK(s.objectNames().size() == 5);
        std::cout << "list editing: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
