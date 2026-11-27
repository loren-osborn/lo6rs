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
struct Leaf : CObject {
    int value = 5;
    LO6RS_DECLARE_CLASS(Leaf, CObject);
};
LO6RS_DEFINE_UNKNOWN_OBJECT(Leaf, UnknownLeaf, "Unknown Leaf")
LO6RS_BEGIN_CLASS(Leaf, "Leaf") LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
struct Owner : CObject {
    Leaf direct;
    std::vector<Leaf> children{Leaf{}};
    std::shared_ptr<Leaf> shared = std::make_shared<Leaf>();
    std::weak_ptr<Leaf> weak = shared;
    Leaf* raw = shared.get();
    std::shared_ptr<const Leaf> constant = shared;
    LO6RS_DECLARE_CLASS(Owner, CObject);
};
LO6RS_BEGIN_CLASS(Owner, "Owner")
LO6RS_PROPERTY(direct, "Direct", object_type<Leaf>());
LO6RS_PROPERTY(children, "Children", sequence_type<Leaf>(object_type<Leaf>()));
LO6RS_PROPERTY(shared, "Shared", shared_object_type<Leaf>());
LO6RS_PROPERTY(weak, "Weak", weak_object_type<Leaf>());
LO6RS_PROPERTY(raw, "Raw", object_pointer_type<Leaf>());
LO6RS_PROPERTY(constant, "Constant", shared_object_type<const Leaf>());
LO6RS_END_CLASS()
int main() {
    try {
        Owner owner;
        editor::Session session;
        session.select(owner);
        session.follow("direct");
        CHECK(&session.inspect() == &owner.direct);
        session.edit("value", 7);
        CHECK(owner.direct.value == 7);
        CHECK(session.undo() && owner.direct.value == 5);
        CHECK(session.back());
        session.follow_path("children", {0});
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
        CHECK(session.read_only());
        THROWS(session.edit("value", 1));
        CHECK(session.back());
        session.select(std::as_const(owner));
        session.follow("direct");
        CHECK(session.read_only());
        THROWS(session.edit("value", 1));
        CHECK(session.back());
        session.follow("shared");
        CHECK(session.read_only());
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
