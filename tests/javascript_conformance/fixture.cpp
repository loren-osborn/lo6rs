#include "fixture.hpp"

LO6RS_DEFINE_UNKNOWN_OBJECT_NAMED(CActor, CUnknownActor, "UnknownActor", "Unknown Actor")
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY(health, "Health", integer_type<int>(0, 100));
LO6RS_PROPERTY(target, "Target", object_pointer_type<CActor>());
LO6RS_PROPERTY(status, "Status",
               bitfield_type<std::uint8_t>({{{"enabled", "Enabled"}, 0, 1, boolean_type(true)},
                                            {{"bias", "Bias"}, 1, 3, integer_type<int>(-4, 3)}}));
LO6RS_PROPERTY(name, "Name", string_type());
LO6RS_PROPERTY(values, "Values",
               sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
LO6RS_PROPERTY(targets, "Targets", sequence_type<CActor*>(object_pointer_type<CActor>()));
LO6RS_METHOD(damage, "Damage", integer_type<int>(), integer_type<int>(0, 100));
LO6RS_METHOD(get_target, "Get Target", object_pointer_type<CActor>());
LO6RS_METHOD(heal, "Heal", integer_type<int>(),
             parameter("amount", integer_type<int>(1, 10, 2), 3));
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CHero, "Hero", "Hero")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(COther, "Other", "Other")
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CMarker, "Marker", "Marker") LO6RS_PROPERTY(point, "Point", value_type<CPoint>());
LO6RS_END_CLASS()
LO6RS_BEGIN_CLASS_NAMED(CNativeDecision, "NativeDecision", "Native decision")
#define DEFINE_EACH_METHOD_FOR_LO6RS(X)                                                            \
    X(                                                                                             \
        required, int, decide, "decide", ([[maybe_unused]] int energy), const, (energy), "Decide", \
        { throw std::logic_error("unknown decision"); }, integer_type<int>(0, 10),                 \
        parameter("energy", integer_type<int>(0, 100)))
LO6RS_END_CLASS()
#undef DEFINE_EACH_METHOD_FOR_LO6RS
LO6RS_BEGIN_CLASS_NAMED(CScriptDecision, "ScriptDecision", "Script decision")
LO6RS_END_CLASS()
