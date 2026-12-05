#include <lo6rs/reflection.hpp>

namespace lo6rs {
const CMetadataSchema& application_metadata_schema() {
    static const CMetadataSchema schema{
        {{"behavior_family", "Behavior family"},
         MetadataTarget::class_definition,
         string_type(),
         false},
        {{"units", "Units"}, MetadataTarget::property, string_type(), false}};
    return schema;
}
} // namespace lo6rs
