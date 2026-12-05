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
struct CLeaf : CObject {
    int value = 5;
    LO6RS_DECLARE_CLASS(CLeaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CLeaf, CUnknownLeaf, "UnknownLeaf", "Unknown Leaf")
LO6RS_BEGIN_CLASS_NAMED(CLeaf, "Leaf", "Leaf") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct COwner : CObject {
    CLeaf direct;
    std::vector<CLeaf> children{CLeaf{}};
    std::shared_ptr<CLeaf> shared = std::make_shared<CLeaf>();
    std::weak_ptr<CLeaf> weak = shared;
    CLeaf* raw = shared.get();
    std::shared_ptr<const CLeaf> constant = shared;
    LO6RS_DECLARE_CLASS(COwner, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(COwner, "Owner", "Owner")
LO6RS_PROPERTY(direct, "Direct", object_type<CLeaf>());
LO6RS_PROPERTY(children, "Children", sequence_type<CLeaf>(object_type<CLeaf>()));
LO6RS_PROPERTY(shared, "Shared", shared_object_type<CLeaf>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<CLeaf>());
LO6RS_PROPERTY(raw, "Raw", object_pointer_type<CLeaf>());
LO6RS_PROPERTY(constant, "Constant", shared_object_type<const CLeaf>());
LO6RS_END_CLASS()
int main() {
    try {
        COwner owner;
        editor::CSession session;
        session.select(owner);
        session.follow("direct");
        CHECK(&session.inspect() == &owner.direct);
        session.edit("value", 7);
        CHECK(owner.direct.value == 7);
        CHECK(session.undo() && owner.direct.value == 5);
        CHECK(session.back());
        session.followPath("children", {0});
        CHECK(&session.inspect() == &owner.children[0]);
        session.edit("value", 8);
        CHECK(owner.children[0].value == 8);
        owner.children.clear();
        THROWS(session.inspect());
        CHECK(session.back());
        session.follow("shared");
        CHECK(&session.inspect() == owner.shared.get());
        CHECK(session.back());
        session.follow("weak");
        CHECK(&session.inspect() == owner.shared.get());
        CHECK(session.back());
        THROWS(session.follow("raw"));
        session.bind("shared", *owner.shared);
        session.follow("raw");
        CHECK(&session.inspect() == owner.shared.get());
        CHECK(session.back());
        session.follow("constant");
        CHECK(session.readOnly());
        THROWS(session.edit("value", 1));
        CHECK(session.back());
        session.select(std::as_const(owner));
        session.follow("direct");
        CHECK(session.readOnly());
        THROWS(session.edit("value", 1));
        CHECK(session.back());
        session.follow("shared");
        CHECK(session.readOnly());
        session.select(owner);
        owner.constant.reset();
        owner.shared.reset();
        THROWS(session.follow("weak"));
        std::cout << "editor navigation PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
