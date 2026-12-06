#pragma once
#include <lo6rs/editor.hpp>

// Shared by the SDK-independent contract and the optional editor smoke tests.
// Each smoke-test executable includes this registration in exactly one TU.
// Keep the persistent property name independent of its native identifier.
struct CSample : lo6rs::CObject {
    int m_value = 10;
    LO6RS_DECLARE_CLASS(CSample, lo6rs::CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CSample, "Sample", "Sample")
LO6RS_PROPERTY_NAMED(m_value, "value", "Value", lo6rs::integer_type<int>(0, 100));
LO6RS_END_CLASS()
