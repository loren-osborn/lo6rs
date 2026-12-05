#pragma once
// Common reflected types and scenario declarations.
#include "engine.hpp"

struct Actor : CObject {
    int health = 75;
    std::uint8_t status = 1;
    Actor* target = nullptr;
    std::string name = "Guard";
    std::vector<std::optional<int>> values{1, 2};
    std::vector<Actor*> targets;
    int damage(int n) {
        return health -= n;
    }
    int heal(int n) {
        return health += n;
    }
    Actor* get_target() const {
        return target;
    }
    LO6RS_DECLARE_CLASS(Actor, CObject);
};
struct Hero : Actor {
    LO6RS_DECLARE_CLASS(Hero, Actor);
};
struct Other : CObject {
    LO6RS_DECLARE_CLASS(Other, CObject);
};

struct Point {
    int x{}, y{};
};
namespace lo6rs::serialization {
template <class F> struct CCodec<Point, F> {
    static void write(std::ostream& out, const Point& p, const CContext& c) {
        CCodec<std::array<int, 2>, F>::write(out, {p.x, p.y}, c);
    }
    static Point read(std::istream& in, const CContext& c) {
        auto p = CCodec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct Marker : CObject {
    Point point{3, 4};
    LO6RS_DECLARE_CLASS(Marker, CObject);
};
// A host-supplied native trampoline exercises genuine virtual dispatch without
// claiming that an engine can synthesize arbitrary C++ vtables at runtime.
struct NativeDecision : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(NativeDecision, CObject);
};
struct ScriptDecision final : NativeDecision {
    CSession& session;
    TestEngine& engine;
    ScriptDecision(CSession& s, TestEngine& e) : session(s), engine(e) {}
    int decide(int energy) const override {
        return lo6rs::memory::any_cast<int>(session.invoke_callable(
            [&](const Array& args) { return engine.call_global("decision", args); },
            *integer_type<int>(0, 10), {{integer_type<int>(0, 100), Passing::VALUE, "energy", {}}},
            {energy}));
    }
    LO6RS_DECLARE_CLASS(ScriptDecision, NativeDecision);
};

void host_callable_state();
void retained_callable_lifetime();
void promoted_fields();
void native_properties();
void custom_values(TestEngine& js);
void runtime_script_dispatch();
void script_class_declarations();
