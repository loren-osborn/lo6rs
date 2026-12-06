#include "custom.hpp"
using namespace lo6rs;
namespace {
constinit int g_calls = 0;
}
namespace lo6rs {
const CMetadataSchema& application_metadata_schema() {
    ++g_calls;
    static const CMetadataSchema schema{
        {{"version", "Version"}, MetadataTarget::CLASS_DEFINITION, integer_type<int>(1, 9), true},
        {{"tag", "Tag"}, MetadataTarget::CLASS_DEFINITION, make_type<CTagType>(), false},
        {{"note", "Note"}, MetadataTarget::CLASS_DEFINITION, string_type(), false},
        {{"priority", "Priority"}, MetadataTarget::PROPERTY, integer_type<int>(0, 10), true},
        {{"visible", "Visible"}, MetadataTarget::PROPERTY, boolean_type(), false},
        {{"enabled", "Enabled"}, MetadataTarget::BOTH, boolean_type(), false}};
    return schema;
}
} // namespace lo6rs
int provider_calls() {
    return g_calls;
}
