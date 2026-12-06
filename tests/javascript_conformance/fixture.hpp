#pragma once
// Common reflected types and scenario declarations.
#include "engine.hpp"

struct CActor : CObject {
    int m_health = 75;
    std::uint8_t m_status = 1;
    CActor* m_pTarget = nullptr;
    std::string m_name = "Guard";
    std::vector<std::optional<int>> m_values{1, 2};
    std::vector<CActor*> m_targets;
    int pick(int) const {
        return 1;
    }
    int pick(double) const {
        return 2;
    }
    int nativeAdd(int n) const {
        return n + 2;
    }
    int damage(int n) {
        return m_health -= n;
    }
    int heal(int n) {
        return m_health += n;
    }
    CActor* getTarget() const {
        return m_pTarget;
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
    int m_x{}, m_y{};
};
namespace lo6rs::serialization {
template <class F> struct CCodec<CPoint, F> {
    static void write(std::ostream& out, const CPoint& p, const CContext& c) {
        CCodec<std::array<int, 2>, F>::write(out, {p.m_x, p.m_y}, c);
    }
    static CPoint read(std::istream& in, const CContext& c) {
        auto p = CCodec<std::array<int, 2>, F>::read(in, c);
        return {p[0], p[1]};
    }
};
} // namespace lo6rs::serialization
struct CMarker : CObject {
    CPoint m_point{3, 4};
    LO6RS_DECLARE_CLASS(CMarker, CObject);
};
// A host-supplied native trampoline exercises genuine virtual dispatch without
// claiming that an engine can synthesize arbitrary C++ vtables at runtime.
struct CNativeDecision : CObject {
    virtual int decide(int energy) const = 0;
    virtual int nativeDecision(int energy) const {
        return energy + 1;
    }
    LO6RS_DECLARE_CLASS(CNativeDecision, CObject);
};
struct CScriptDecision final : CNativeDecision {
    CSession& m_session;
    CTestEngine& m_engine;
    CScriptDecision(CSession& s, CTestEngine& e) : m_session(s), m_engine(e) {}
    int decide(int energy) const override {
        return lo6rs::memory::any_cast<int>(m_session.invokeCallable(
            [&](const Array& args) { return m_engine.callGlobal("decision", args); },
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

#if defined(LO6RS_TEST_NODE) || defined(LO6RS_TEST_SHARED_DUKTAPE) || defined(LO6RS_TEST_SHARED_LUA)
void shared_engine_calls();
#endif
