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
        auto x = generic.insert_value({"one", "One"}, memory::any(1));
        auto y = generic.insert_value({"two", "Two"}, memory::any(2));
        CHECK(memory::any_cast<int>(generic.copy_item(x)) == 1);
        generic.assign_item(x, 5);
        CHECK(list.at(Index{x}) == 5);
        THROWS(generic.assign_item(x, 11));
        THROWS(generic.insert_value({"one", "Other"}, 2));
        CHECK(generic.size() == 2);
        generic.erase_id(y);
        THROWS(generic.copy_item(y));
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
        auto choices = s.list_choices("item");
        CHECK(choices.size() == 1 && choices.front().first == x);
        s.choose_list_item("item", x);
        CHECK(a.item == Index{x});
        THROWS(s.choose_list_item("item", y));
        CHECK(s.undo());
        CHECK(a.item.is_null());
        CHECK(s.redo());
        CHECK(s.object_choices("peer") == std::vector<std::string>({"a", "d"}));
        CHECK(s.object_choices("readonly") == std::vector<std::string>({"a", "c", "d"}));
        s.choose_object("peer", "d");
        CHECK(a.peer == &d);
        THROWS(s.choose_object("peer", "c"));
        THROWS(s.choose_object("peer", "o"));
        s.choose_object("readonly", "c");
        CHECK(a.readonly == &c);
        auto& copy = dynamic_cast<Actor&>(s.duplicate("copy"));
        CHECK(&copy != &a && copy.item == a.item && copy.peer == &d && copy.readonly == &c);
        THROWS(s.duplicate("copy"));
        CHECK(s.object_names().size() == 5);
        std::cout << "list editing: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
