#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY_NAMED(m_name, "name", "Name", string_type());
LO6RS_PROPERTY_NAMED(m_number, "number", "Number", integer_type<int>());
LO6RS_PROPERTY_NAMED(m_words, "words", "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY_NAMED(m_wide, "wide", "Wide", integer_type<std::uint64_t>());
LO6RS_PROPERTY_NAMED(m_samples, "samples", "Samples", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY_NAMED(m_pNext, "next", "Next", object_pointer_type<CRecord>());
LO6RS_END_CLASS()
