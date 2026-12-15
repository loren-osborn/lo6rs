#include <ilcpl/type_catalog.hpp>
#include <lo6rs/reflection/macros.hpp>
#include <lo6rs/reflection/scalar_types.hpp>

// Exercise actual class declaration, publication, property access and method
// invocation without including the entire native reflection umbrella.
namespace {
using namespace lo6rs;
struct CNarrowActor : CObject {
    int m_health = 5;
    int increment(int amount) {
        m_health += amount;
        return m_health;
    }
    LO6RS_DECLARE_CLASS(CNarrowActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CNarrowActor, "NarrowActor", "Narrow Actor")
LO6RS_PROPERTY_NAMED(m_health, "health", "Health", integer_type<int>(0, 10));
LO6RS_METHOD(increment, "Increment", integer_type<int>(),
             parameter("amount", integer_type<int>(0, 5), 2));
LO6RS_END_CLASS()
} // namespace

bool narrow_reflection_contract() {
    const auto& cls = CNarrowActor::GetStaticClassInfo();
    auto object_ptr = cls.create();
    const auto& health = cls.property("health");
    const auto& increment = cls.method("increment");
    // The installed and source targets both expose the same embedded native catalog.
    ilcpl::CTypeCatalog catalog;
    const auto& signature = increment.nativeSignature();
    increment.registerNativeTypes(catalog);
    if (signature.m_pReturnType->id() != ilcpl::type_id<int>() ||
        signature.m_parameters.size() != 1 ||
        signature.m_parameters[0].m_pType->id() != ilcpl::type_id<int>() ||
        increment.nativeReceiverType().id() != ilcpl::type_id<CNarrowActor>() ||
        !catalog.find(ilcpl::type_id<decltype(&CNarrowActor::increment)>()) ||
        !health.type().nativeDescriptor() ||
        health.type().nativeDescriptor()->id() != ilcpl::type_id<int>())
        return false;
    CObjectView view(*object_ptr);
    if (!cls.isPublished() || cls.parent() != &CObject::GetStaticClassInfo() ||
        health.get<int>(*object_ptr) != 5 || !view.alive())
        return false;
    health.set(*object_ptr, 6);
    if (memory::any_cast<int>(increment.invoke(*object_ptr, {})) != 8)
        return false;
    try {
        health.set(*object_ptr, 11);
        return false;
    } catch (const std::out_of_range&) {
        if (health.get<int>(*object_ptr) != 8)
            return false;
    }
    object_ptr.reset();
    return !view.alive();
}
