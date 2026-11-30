#include "fixture.hpp"

LO6RS_BEGIN_CLASS(Base, "Base")
LO6RS_PROPERTY(number, "Number", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(Entry, "Entry")
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(words, "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY(next, "Next", object_pointer_type<Entry>());
LO6RS_PROFILE("reordered", "Reordered", {{"next", "Next"}, {"words", "Words"}, {"name", "Name"}});
LO6RS_PROFILE("old", "Old", {{"name", "Name"}, {"next", "Next"}});
LO6RS_PROFILE("counted", "Counted",
              {CSerializedField::adapt<Entry, std::string>(
                   "Name", string_type(),
                   [](const Entry& e) {
                       ++Entry::getter_calls;
                       return e.name;
                   },
                   [](Entry& e, std::string v) { e.name = std::move(v); }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_PROFILE("future", "Future",
              {{"name", "Name"},
               {"words", "Words"},
               CSerializedField::adapt<Entry, std::string>(
                   "Future Value", string_type(), [](const Entry& e) { return e.future; },
                   [](Entry& e, std::string v) { e.future = std::move(v); }),
               {"next", "Next"}});
LO6RS_PROFILE("future-graph", "Future graph",
              {{"name", "Name"},
               {"words", "Words"},
               {"next", "Next"},
               CSerializedField::adapt<Entry, std::shared_ptr<Entry>>(
                   "Future Link", shared_object_type<Entry>(),
                   [](const Entry& e) { return e.future_link; },
                   [](Entry& e, std::shared_ptr<Entry> v) { e.future_link = std::move(v); })});
LO6RS_PROFILE("wrong", "Wrong",
              {CSerializedField::adapt<Entry, int>(
                   "Name", integer_type<int>(), [](const Entry& e) { return e.number; },
                   [](Entry& e, int v) { e.number = v; }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS(TreeRoot, "Tree root")
LO6RS_PROPERTY(embedded, "Embedded", object_type<Entry>());
LO6RS_PROPERTY(child, "Child", shared_object_type<Base>());
LO6RS_PROPERTY(empty, "Empty", shared_object_type<Base>());
LO6RS_END_CLASS()
