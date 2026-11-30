#include "fixture.hpp"

LO6RS_BEGIN_CLASS(UnknownLeaf, "Unknown Merge Leaf")
LO6RS_END_UNKNOWN_CLASS()
LO6RS_REGISTER_UNKNOWN(Leaf, UnknownLeaf)
LO6RS_BEGIN_CLASS(Leaf, "Leaf")
LO6RS_PROPERTY(value, "Value", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Other, "Other")
LO6RS_PROPERTY(label, "Label", string_type());
LO6RS_PROFILE_NAMED("historical", "Historical Other", "missing", "Missing", {{"label", "Label"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Root, "Root")
LO6RS_PROPERTY(children, "Children",
               sequence_type<std::shared_ptr<Leaf>>(shared_object_type<Leaf>()));
LO6RS_PROPERTY(values, "Values",
               sequence_type<std::optional<std::array<int, 2>>>(
                   optional_type(array_type<int, 2>(integer_type<int>()))));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(EmbeddedRoot, "Embedded Root")
LO6RS_PROPERTY(single, "Single", object_type<Leaf>());
LO6RS_PROPERTY(nested, "Nested",
               sequence_type<std::optional<Leaf>>(optional_type(object_type<Leaf>())));
LO6RS_PROPERTY(omitted, "Omitted", object_type<Leaf>());
LO6RS_PROFILE("partial", "Partial Embedded Root", {{"single", "Single"}, {"nested", "Nested"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Branch, "Branch")
LO6RS_PROPERTY(link, "Link", shared_object_type<Leaf>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(UnknownBranch, "Unknown Merge Branch")
LO6RS_END_UNKNOWN_CLASS()
LO6RS_REGISTER_UNKNOWN(Branch, UnknownBranch)
LO6RS_BEGIN_CLASS(NarrowRoot, "Narrow Root")
LO6RS_PROPERTY(broad_leaf, "Broad Leaf", shared_object_type<CObject>());
LO6RS_PROPERTY(broad_branch, "Broad Branch", shared_object_type<CObject>());
LO6RS_PROPERTY(narrow_branch, "Narrow Branch", shared_object_type<Branch>());
LO6RS_END_CLASS()
