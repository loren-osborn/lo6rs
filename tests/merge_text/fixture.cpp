#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CUnknownLeaf, "UnknownLeaf", "Unknown Merge Leaf")
LO6RS_END_UNKNOWN_CLASS()
LO6RS_REGISTER_UNKNOWN(CLeaf, CUnknownLeaf)
LO6RS_BEGIN_CLASS_NAMED(CLeaf, "Leaf", "Leaf")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other")
LO6RS_PROPERTY_NAMED(m_label, "label", "Label", string_type());
LO6RS_PROFILE_NAMED("historical", "Historical Other", "missing", "Missing", {{"label", "Label"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CRoot, "Root", "Root")
LO6RS_PROPERTY_NAMED(m_children, "children", "Children",
                     sequence_type<std::shared_ptr<CLeaf>>(shared_object_type<CLeaf>()));
LO6RS_PROPERTY_NAMED(m_values, "values", "Values",
                     sequence_type<std::optional<std::array<int, 2>>>(
                         optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEmbeddedRoot, "EmbeddedRoot", "Embedded Root")
LO6RS_PROPERTY_NAMED(m_single, "single", "Single", object_type<CLeaf>());
LO6RS_PROPERTY_NAMED(m_nested, "nested", "Nested",
                     sequence_type<std::optional<CLeaf>>(optional_type(object_type<CLeaf>())));
LO6RS_PROPERTY_NAMED(m_omitted, "omitted", "Omitted", object_type<CLeaf>());
LO6RS_PROFILE("partial", "Partial Embedded Root", {{"single", "Single"}, {"nested", "Nested"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CBranch, "Branch", "Branch")
LO6RS_PROPERTY_NAMED(m_pLink, "link", "Link", shared_object_type<CLeaf>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CUnknownBranch, "UnknownBranch", "Unknown Merge Branch")
LO6RS_END_UNKNOWN_CLASS()
LO6RS_REGISTER_UNKNOWN(CBranch, CUnknownBranch)
LO6RS_BEGIN_CLASS_NAMED(CNarrowRoot, "NarrowRoot", "Narrow Root")
LO6RS_PROPERTY_NAMED(m_pBroadLeaf, "broad_leaf", "Broad Leaf", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pBroadBranch, "broad_branch", "Broad Branch", shared_object_type<CObject>());
LO6RS_PROPERTY_NAMED(m_pNarrowBranch, "narrow_branch", "Narrow Branch",
                     shared_object_type<CBranch>());
LO6RS_END_CLASS()
