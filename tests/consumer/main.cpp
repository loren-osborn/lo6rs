#include <lo6rs/lo6rs.hpp>
LO6RS_DEFINE_EMPTY_METADATA_SCHEMA()
#include <iostream>
LO6RS_DEFINE_DEFAULT_ALLOCATOR()
using namespace lo6rs;
struct CConsumerObject : CObject {
    int value = 7;
    LO6RS_DECLARE_CLASS(CConsumerObject, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CConsumerObject, "ConsumerObject", "Consumer Object")
LO6RS_PROPERTY(value, "Value", integer_type<int>(0, 10));
LO6RS_END_CLASS()
bool stream_component_roundtrip();
bool reflected_serialization_roundtrip();
bool narrow_reflection_contract();
bool narrow_editor_contract();
bool narrow_tree_contract();
bool binary_document_roundtrip(const CObject& object);
int main() {
    if (!stream_component_roundtrip() || !reflected_serialization_roundtrip() ||
        !narrow_reflection_contract() || !narrow_editor_contract() || !narrow_tree_contract())
        return 1;
    try {
        CConsumerObject object;
        if (!binary_document_roundtrip(object))
            return 1;
        for (auto f : serialization::formats()) {
            std::stringstream s;
            serialization::write_object(s, object, *f);
            CConsumerObject loaded;
            loaded.value = 0;
            serialization::read_object(s, loaded, *f);
            if (loaded.value != 7)
                return 1;
        }
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
