#include "fixture.hpp"

LO6RS_BEGIN_CLASS_NAMED(CRecord, "Record", "Record")
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(number, "Number", integer_type<int>());
LO6RS_PROPERTY(words, "Words", sequence_type<std::string>(string_type()));
LO6RS_PROPERTY(wide, "Wide", integer_type<std::uint64_t>());
LO6RS_PROPERTY(samples, "Samples", sequence_type<int>(integer_type<int>()));
LO6RS_PROPERTY(next, "Next", object_pointer_type<CRecord>());
LO6RS_END_CLASS()
