#include "custom.hpp"
using namespace lo6rs;
namespace {
constinit int calls = 0;
}
namespace lo6rs {
const CMetadataSchema& application_metadata_schema() {
    ++calls;
    static const CMetadataSchema schema{
        {{"version", "Version"}, MetadataTarget::class_definition, integer_type<int>(1, 9), true},
        {{"tag", "Tag"}, MetadataTarget::class_definition, make_type<TagType>(), false},
        {{"note", "Note"}, MetadataTarget::class_definition, string_type(), false},
        {{"priority", "Priority"}, MetadataTarget::property, integer_type<int>(0, 10), true},
        {{"visible", "Visible"}, MetadataTarget::property, boolean_type(), false},
        {{"enabled", "Enabled"}, MetadataTarget::both, boolean_type(), false}};
    return schema;
}
} // namespace lo6rs
int provider_calls() {
    return calls;
}
