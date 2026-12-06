#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CBase, "Base", "Base")
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<int>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CEntry, "Entry", "Entry")
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_PROPERTY_NAMED(m_words, "words", "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CEntry>());
LO6RS_PROFILE("reordered", "Reordered", {{"next", "Next"}, {"words", "Words"}, {"name", "Name"}});
LO6RS_PROFILE("old", "Old", {{"name", "Name"}, {"next", "Next"}});
LO6RS_PROFILE("counted", "Counted",
              {CSerializedField::adapt<CEntry, std::string>(
                   "Name", string_type(),
                   [](const CEntry& e) {
                       ++CEntry::sm_getterCalls;
                       return e.m_name;
                   },
                   [](CEntry& e, std::string v) { e.m_name = std::move(v); }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_PROFILE("future", "Future",
              {{"name", "Name"},
               {"words", "Words"},
               CSerializedField::adapt<CEntry, std::string>(
                   "Future Value", string_type(), [](const CEntry& e) { return e.m_future; },
                   [](CEntry& e, std::string v) { e.m_future = std::move(v); }),
               {"next", "Next"}});
LO6RS_PROFILE("future-graph", "Future graph",
              {{"name", "Name"},
               {"words", "Words"},
               {"next", "Next"},
               CSerializedField::adapt<CEntry, std::shared_ptr<CEntry>>(
                   "Future Link", shared_object_type<CEntry>(),
                   [](const CEntry& e) { return e.m_pFutureLink; },
                   [](CEntry& e, std::shared_ptr<CEntry> v_ptr) {
                       e.m_pFutureLink = std::move(v_ptr);
                   })});
LO6RS_PROFILE("wrong", "Wrong",
              {CSerializedField::adapt<CEntry, int>(
                   "Name", integer_type<int>(), [](const CEntry& e) { return e.m_number; },
                   [](CEntry& e, int v) { e.m_number = v; }),
               {"words", "Words"},
               {"next", "Next"}});
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CTreeRoot, "TreeRoot", "Tree root")
LO6RS_PROPERTY_NAMED(m_embedded, "embedded", "Embedded", object_type<CEntry>());
LO6RS_PROPERTY_NAMED(m_pChild, "child", "Child", shared_object_type<CBase>());
LO6RS_PROPERTY_NAMED(m_pEmpty, "empty", "Empty", shared_object_type<CBase>());
LO6RS_END_CLASS()
