#include <lo6rs/lo6rs.hpp>
#include <iostream>

namespace lo6rs_test_list_editing {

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
struct CTag {};
using Index = CListIndex<CTag>;
CList<int, CTag>& catalog() {
    static CList<int, CTag> list({"catalog", "Catalog"}, integer_type<int>(0, 10));
    return list;
}
struct CActor : CObject {
    Index m_item;
    CActor* m_pPeer = nullptr;
    const CActor* m_pReadonly = nullptr;
    int m_health = 3;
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
LO6RS_PROPERTY_NAMED(m_item, "item", "Item", list_item_type(&catalog));
LO6RS_PROPERTY_NAMED(m_pPeer, "peer", "Peer", object_pointer_type<CActor>());
LO6RS_PROPERTY_NAMED(m_pReadonly, "readonly", "Read Only", object_pointer_type<const CActor>());
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 10));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CDerived, "Derived", "Derived")
LO6RS_END_CLASS() LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other") LO6RS_END_CLASS() int run() {
    try {
        auto& list = catalog();
        CListBase& generic = list;
        LO6RS_TEST_CHECK(generic.editable());
        auto x = generic.insertValue({"one", "One"}, memory::any(1));
        auto y = generic.insertValue({"two", "Two"}, memory::any(2));
        LO6RS_TEST_CHECK(memory::any_cast<int>(generic.copyItem(x)) == 1);
        generic.assignItem(x, 5);
        LO6RS_TEST_CHECK(list.at(Index{x}) == 5);
        LO6RS_TEST_THROWS(generic.assignItem(x, 11));
        LO6RS_TEST_THROWS(generic.insertValue({"one", "Other"}, 2));
        LO6RS_TEST_CHECK(generic.size() == 2);
        generic.eraseId(y);
        LO6RS_TEST_THROWS(generic.copyItem(y));
        LO6RS_TEST_CHECK(!class_list().editable());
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
        LO6RS_TEST_CHECK(choices.size() == 1 && choices.front().first == x);
        s.chooseListItem("item", x);
        LO6RS_TEST_CHECK(a.m_item == Index{x});
        LO6RS_TEST_THROWS(s.chooseListItem("item", y));
        LO6RS_TEST_CHECK(s.undo());
        LO6RS_TEST_CHECK(a.m_item.isNull());
        LO6RS_TEST_CHECK(s.redo());
        LO6RS_TEST_CHECK(s.objectChoices("peer") == std::vector<std::string>({"a", "d"}));
        LO6RS_TEST_CHECK(s.objectChoices("readonly") == std::vector<std::string>({"a", "c", "d"}));
        s.chooseObject("peer", "d");
        LO6RS_TEST_CHECK(a.m_pPeer == &d);
        LO6RS_TEST_THROWS(s.chooseObject("peer", "c"));
        LO6RS_TEST_THROWS(s.chooseObject("peer", "o"));
        s.chooseObject("readonly", "c");
        LO6RS_TEST_CHECK(a.m_pReadonly == &c);
        auto& copy = dynamic_cast<CActor&>(s.duplicate("copy"));
        LO6RS_TEST_CHECK(&copy != &a && copy.m_item == a.m_item && copy.m_pPeer == &d &&
                         copy.m_pReadonly == &c);
        LO6RS_TEST_THROWS(s.duplicate("copy"));
        LO6RS_TEST_CHECK(s.objectNames().size() == 5);
        std::cout << "list editing: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}
} // namespace lo6rs_test_list_editing

#undef LO6RS_TEST_CHECK
#undef LO6RS_TEST_THROWS

#ifndef LO6RS_CONSOLIDATED_TESTS
int main() {
    return lo6rs_test_list_editing::run();
}
#endif
