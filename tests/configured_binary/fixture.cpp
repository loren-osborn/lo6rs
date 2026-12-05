#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base")
LO6RS_PROPERTY(number, "Number", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEntry, "Entry", "Entry")
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(words, "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY(next, "Next", object_pointer_type<CEntry>());
LO6RS_PROFILE("reordered", "Reordered", {{"next", "Next"}, {"words", "Words"}, {"name", "Name"}});
LO6RS_PROFILE("old", "Old", {{"name", "Name"}, {"next", "Next"}});
LO6RS_PROFILE("counted", "Counted",
              {CSerializedField::adapt<CEntry, std::string>(
                   "Name", string_type(),
                   [](const CEntry& e) {
                       ++CEntry::getter_calls;
                       return e.name;
                   },
                   [](CEntry& e, std::string v) { e.name = std::move(v); }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_PROFILE("future", "Future",
              {{"name", "Name"},
               {"words", "Words"},
               CSerializedField::adapt<CEntry, std::string>(
                   "Future Value", string_type(), [](const CEntry& e) { return e.future; },
                   [](CEntry& e, std::string v) { e.future = std::move(v); }),
               {"next", "Next"}});
LO6RS_PROFILE("future-graph", "Future graph",
              {{"name", "Name"},
               {"words", "Words"},
               {"next", "Next"},
               CSerializedField::adapt<CEntry, std::shared_ptr<CEntry>>(
                   "Future Link", shared_object_type<CEntry>(),
                   [](const CEntry& e) { return e.future_link; },
                   [](CEntry& e, std::shared_ptr<CEntry> v) { e.future_link = std::move(v); })});
LO6RS_PROFILE("wrong", "Wrong",
              {CSerializedField::adapt<CEntry, int>(
                   "Name", integer_type<int>(), [](const CEntry& e) { return e.number; },
                   [](CEntry& e, int v) { e.number = v; }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CTreeRoot, "TreeRoot", "Tree root")
LO6RS_PROPERTY(embedded, "Embedded", object_type<CEntry>());
LO6RS_PROPERTY(child, "Child", shared_object_type<CBase>());
LO6RS_PROPERTY(empty, "Empty", shared_object_type<CBase>());
LO6RS_END_CLASS()
