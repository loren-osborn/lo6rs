#include <lo6rs/serialization/inline_objects.hpp>

// Exercise actual native inline-object instantiation with the narrow header,
// not just an empty include probe. Both independent consumers compile this TU.
namespace {
using namespace lo6rs;
struct ConsumerChild : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(ConsumerChild, CObject);
};
struct ConsumerParent : CObject {
    ConsumerChild child;
    LO6RS_DECLARE_CLASS(ConsumerParent, CObject);
};
LO6RS_BEGIN_CLASS(ConsumerChild, "Consumer Serialization Child")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(ConsumerParent, "Consumer Serialization Parent")
LO6RS_PROPERTY(child, "Child", object_type<ConsumerChild>());
LO6RS_END_CLASS()
} // namespace

bool reflected_serialization_roundtrip() {
    using namespace lo6rs::serialization;
    ConsumerParent source;
    for (auto f : formats()) {
        std::ostringstream out;
        write_object(out, source, *f);
        std::istringstream in(out.str());
        ConsumerParent loaded;
        loaded.child.value = 0;
        read_object_strict(in, loaded, *f);
        if (loaded.child.value != 7)
            return false;
        std::istringstream malformed;
        try {
            read_object_strict(malformed, loaded, *f);
            return false;
        } catch (const CError&) {
            if (loaded.child.value != 7)
                return false;
        }
    }
    return true;
}
