#include "fixture.hpp"

void retained_callable_lifetime() {
    CSession::Callable retained;
    {
        CTestEngine engine;
        engine.evaluate(
            "var persistent = (function(){var n=0; return function(x){return n+=x;};})(); void 0;");
        retained = engine.retain_global_callable("persistent");
        CHECK(std::get<double>(retained({2.0})) == 2);
        auto copy = retained;
        engine.evaluate("persistent=function(){return -1;}; void 0;");
        CHECK(std::get<double>(engine.call_global("persistent", {})) == -1);
        CHECK(std::get<double>(copy({3.0})) == 5);
        CHECK(std::get<double>(retained({4.0})) == 9);
        THROWS(engine.retain_global_callable("missing"));
        THROWS(engine.retain_global_callable(""));
        engine.evaluate("var throwing=function(){throw new Error('retained error');}; void 0;");
        auto throwing = engine.retain_global_callable("throwing");
        THROWS(throwing({}));
        CHECK(std::get<double>(retained({1.0})) == 10);
        // Inspect the adapter's root table through the shared test protocol.
        // The ordinary user-facing API never needs these private helpers.
        engine.evaluate("var rootProbe=function(){return 11;}; void 0;");
        {
            auto root = engine.retain_global_callable("rootProbe");
            CHECK(std::get<double>(root({})) == 11);
            CHECK(std::get<double>(engine.evaluate("__lo6rs_call_retained(4,['array',[]])[1]")) ==
                  11);
        }
        // IDs 1, 2 (failed capture of missing), 3 (throwing), 4 (probe).
        THROWS(engine.evaluate("__lo6rs_call_retained(4,['array',[]])[1]"));

#ifndef LO6RS_TEST_NODE
        // Verify actual heap-root removal after the last native handle is released.
        engine.evaluate("var finalized=0; var collectible=function(){return 7;}; "
                        "Duktape.fin(collectible,function(){finalized++;}); void 0;");
        {
            auto root = engine.retain_global_callable("collectible");
            engine.evaluate("collectible=null; Duktape.gc(); void 0;");
            CHECK(std::get<double>(engine.evaluate("finalized")) == 0);
            CHECK(std::get<double>(root({})) == 7);
        }
        CHECK(std::get<double>(engine.evaluate("Duktape.gc(); Duktape.gc(); finalized")) == 1);
#endif
    }
    THROWS(retained({1.0}));
}
// A host callable is a registered instance, not a fresh copy per invocation.
void host_callable_state() {
    CTestEngine js;
    js.bind_host_callable("counter", [count = 0](const Array& args) mutable -> CValue {
        if (!args.empty())
            throw std::invalid_argument("counter takes no arguments");
        return static_cast<double>(++count);
    });
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 1);
    THROWS(js.evaluate("lo6rsHost.call('counter', 1)"));
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 2);
    THROWS(js.bind_host_callable("counter", [](const Array&) -> CValue { return {}; }));
    CHECK(std::get<double>(js.evaluate("lo6rsHost.call('counter')")) == 3);
    THROWS(js.bind_host_callable("empty", {}));
    THROWS(js.bind_host_callable("__lo6rs_private", [](const Array&) -> CValue { return {}; }));
    THROWS(js.evaluate("lo6rsHost.call('missing')"));
    js.bind_host_callable("echo", [](const Array& args) -> CValue { return args; });
    CHECK(std::get<bool>(js.evaluate("var r=lo6rsHost.call('echo',null,true,3,'x',[4]); "
                                     "r.length===5 && r[0]===null && r[1]===true && "
                                     "r[2]===3 && r[3]==='x' && r[4][0]===4")));
}
