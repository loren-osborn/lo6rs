#pragma once
// Common reflected types and scenario declarations.
#include "engine.hpp"

struct CActor : CObject {
    int health = 75;
    std::uint8_t status = 1;
    CActor* target = nullptr;
    std::string name = "Guard";
    std::vector<std::optional<int>> values{1, 2};
    std::vector<CActor*> targets;
    int damage(int n) {
        return health -= n;
    }
    int heal(int n) {
        return health += n;
    }
    CActor* get_target() const {
        return target;
    }
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
struct CHero : CActor {
    LO6RS_DECLARE_CLASS(CHero, CActor);
};
struct COther : CObject {
    LO6RS_DECLARE_CLASS(COther, CObject);
};

struct CPoint {
    int x{}, y{};
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& out, const CPoint& p, const CContext& c) {
        CCodec<std::array<int, 2>, F>::write(out, {p.x, p.y}, c);
    }
    static CPoint read(std::istream& in, const CContext& c) {
        auto p = CCodec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct CMarker : CObject {
    CPoint point{3, 4};
    LO6RS_DECLARE_CLASS(CMarker, CObject);
};
// A host-supplied native trampoline exercises genuine virtual dispatch without
// claiming that an engine can synthesize arbitrary C++ vtables at runtime.
struct CNativeDecision : CObject {
    virtual int decide(int energy) const = 0;
    LO6RS_DECLARE_CLASS(CNativeDecision, CObject);
};
struct CScriptDecision final : CNativeDecision {
    CSession& session;
    CTestEngine& engine;
    CScriptDecision(CSession& s, CTestEngine& e) : session(s), engine(e) {}
    int decide(int energy) const override {
        return lo6rs::memory::any_cast<int>(session.invokeCallable(
            [&](const Array& args) { return engine.call_global("decision", args); },
            *integer_type<int>(0, 10), {{integer_type<int>(0, 100), Passing::VALUE, "energy", {}}},
            {energy}));
    }
    LO6RS_DECLARE_CLASS(CScriptDecision, CNativeDecision);
};

void host_callable_state();
void retained_callable_lifetime();
void promoted_fields();
void native_properties();
void custom_values(CTestEngine& js);
void runtime_script_dispatch();
void script_class_declarations();
