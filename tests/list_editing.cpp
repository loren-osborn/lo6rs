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
struct CTag {};
using Index = CListIndex<CTag>;
CList<int, CTag>& catalog() {
    static CList<int, CTag> list({"catalog", "Catalog"}, integer_type<int>(0, 10));
    return list;
}
struct CActor : CObject {
    Index item;
    CActor* peer = nullptr;
    const CActor* readonly = nullptr;
    int health = 3;
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
struct CDerived : CActor {
    LO6RS_DECLARE_CLASS(CDerived, CActor);
};
struct COther : CObject {
    LO6RS_DECLARE_CLASS(COther, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CActor, CUnknownActor, "UnknownActor", "Unknown Actor")
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY(item, "Item", list_item_type(&catalog));
LO6RS_PROPERTY(peer, "Peer", object_pointer_type<CActor>());
LO6RS_PROPERTY(readonly, "Read Only", object_pointer_type<const CActor>());
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 10));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other") LO6RS_END_CLASS() int main() {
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
        CActor a;
        CDerived d;
        COther o;
        const CActor c;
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
        CHECK(a.item.isNull());
        CHECK(s.redo());
        CHECK(s.objectChoices("peer") == std::vector<std::string>({"a", "d"}));
        CHECK(s.objectChoices("readonly") == std::vector<std::string>({"a", "c", "d"}));
        s.chooseObject("peer", "d");
        CHECK(a.peer == &d);
        THROWS(s.chooseObject("peer", "c"));
        THROWS(s.chooseObject("peer", "o"));
        s.chooseObject("readonly", "c");
        CHECK(a.readonly == &c);
        auto& copy = dynamic_cast<CActor&>(s.duplicate("copy"));
        CHECK(&copy != &a && copy.item == a.item && copy.peer == &d && copy.readonly == &c);
        THROWS(s.duplicate("copy"));
        CHECK(s.objectNames().size() == 5);
        std::cout << "list editing: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
