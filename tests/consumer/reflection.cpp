#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

// Exercise actual class declaration, publication, property access and method
// invocation without including the entire native reflection umbrella.
namespace {
using namespace lo6rs;
struct CNarrowActor : CObject {
    int health = 5;
    int increment(int amount) {
        health += amount;
        return health;
    }
    LO6RS_DECLARE_CLASS(CNarrowActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNarrowActor, "NarrowActor", "Narrow Actor")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 10));
LO6RS_METHOD(increment, "Increment", integer_type<int>(),
             parameter("amount", integer_type<int>(0, 5), 2));
LO6RS_END_CLASS()
} // namespace

bool narrow_reflection_contract() {
    const auto& cls = CNarrowActor::staticClassInfo();
    auto object = cls.create();
    const auto& health = cls.property("health");
    const auto& increment = cls.method("increment");
    CObjectView view(*object);
    if (!cls.isPublished() || cls.parent() != &CObject::staticClassInfo() ||
        health.get<int>(*object) != 5 || !view.alive())
        return false;
    health.set(*object, 6);
    if (memory::any_cast<int>(increment.invoke(*object, {})) != 8)
        return false;
    try {
        health.set(*object, 11);
        return false;
    } catch (const std::out_of_range&) {
        if (health.get<int>(*object) != 8)
            return false;
    }
    object.reset();
    return !view.alive();
}
