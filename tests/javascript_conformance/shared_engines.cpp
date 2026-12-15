#include "fixture.hpp"
#include <ilcpl/native_objects.hpp>
#ifdef LO6RS_TEST_NODE
#include <lo6rs/scripting/native_boundary.hpp>
#include <ilcpl/bindings/node.hpp>
#endif
#ifdef LO6RS_TEST_SHARED_DUKTAPE
#include <lo6rs/duktape.hpp>
#endif
#ifdef LO6RS_TEST_SHARED_LUA
#include <lo6rs/lua.hpp>
#endif

namespace {
// The primary realm uses JavaScript; the peer may use JavaScript or Lua. Keep
// the expressions explicit so the test exercises real adapter transport and
// not just the shared CSession facade. Each pair has independent realm roots.
struct CPeerProgram {
    const char* m_pRead;
    const char* m_pWrite;
    const char* m_pCalls;
    const char* m_pAmbiguous;
    const char* m_pInvalidEdit;
    const char* m_pReadOnly;
    const char* m_pCallback;
    const char* m_pReplace;
    const char* m_pForward;
    const char* m_pExpired;
};

#ifdef LO6RS_TEST_SHARED_DUKTAPE
constexpr CPeerProgram JS_PROGRAM{
    "actor.health",
    "actor.health=60; actor.health",
    "actor.pick('56.')===1 && actor.pick('56.0')===2 && actor.native_add()===5",
    "actor.pick(56)",
    "actor.health='60'",
    "observer.damage(1)",
    "function peerStep(self,n){return self.health+n;} "
    "function peerDecision(self,n){return (n+2)+'.';} "
    "function peerRequired(self,n){return 3;} void 0;",
    "peerStep=null; peerDecision=null; peerRequired=null; void 0;",
    "lo6rsHost.call('forward',actor,2)",
    "expired.health"};
#endif
#ifdef LO6RS_TEST_SHARED_LUA
constexpr CPeerProgram LUA_PROGRAM{
    "return actor.health",
    "actor.health=60; return actor.health",
    "return actor:pick('56.')==1 and actor:pick('56.0')==2 and actor:native_add()==5",
    "return actor:pick(56)",
    "actor.health='60'",
    "return observer:damage(1)",
    "function peerStep(self,n) return self.health+n end "
    "function peerDecision(self,n) return string.format('%.0f',n+2)..'.' end "
    "function peerRequired(self,n) return 3 end",
    "peerStep=nil; peerDecision=nil; peerRequired=nil; collectgarbage()",
    "return lo6rsHost.call('forward',actor,2)",
    "return expired.health"};
#endif

template <class Peer> void shared_pair(const CPeerProgram& program, const char* class_name_ptr) {
    auto session_ptr = std::make_shared<CSession>();
    CTestEngine primary(*session_ptr);
    CHero actor;
    auto token = session_ptr->bind(actor);
    auto handle = session_ptr->nativeHandle(token);
    const auto const_token = session_ptr->bind(std::as_const(actor));
    primary.bind("actor", actor);
    primary.bind("observer", std::as_const(actor));
    CSession::Callable retained;
    std::unique_ptr<CObject> decision_ptr;
    {
        Peer peer(*session_ptr);
        peer.bind("actor", actor);
        peer.bind("observer", std::as_const(actor));
        LO6RS_TEST_CHECK(std::get<double>(peer.evaluate(program.m_pRead)) == 75);
        LO6RS_TEST_CHECK(std::get<double>(peer.evaluate(program.m_pWrite)) == 60);
        LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("actor.health")) == 60);
        LO6RS_TEST_CHECK(std::get<bool>(peer.evaluate(program.m_pCalls)));
        LO6RS_TEST_THROWS(peer.evaluate(program.m_pAmbiguous));
        LO6RS_TEST_THROWS(peer.evaluate(program.m_pInvalidEdit));
        LO6RS_TEST_THROWS(peer.evaluate(program.m_pReadOnly));
        LO6RS_TEST_CHECK(actor.m_health == 60);

        // Invoke the same inherited native method through ILCPL directly. No
        // extra registration or owning handle should be necessary.
        ilcpl::CTypeCatalog catalog(memory::resource());
        const auto method = ilcpl::CMethod::bind<&CActor::damage>(catalog);
        const ilcpl::BoundaryValue arguments[]{ilcpl::CNumber{5, {}}};
        LO6RS_TEST_CHECK(method.invoke(session_ptr->nativeObjectRegistry(), handle, arguments));
        LO6RS_TEST_CHECK(actor.m_health == 55);
        LO6RS_TEST_CHECK(!method.invoke(session_ptr->nativeObjectRegistry(),
                                        session_ptr->nativeHandle(const_token), arguments));
        LO6RS_TEST_CHECK(actor.m_health == 55);

        peer.evaluate(program.m_pCallback);
        retained = peer.retainGlobalCallable("peerStep");
        primary.bindHostCallable("peerStep", retained);
        primary.evaluate("function primaryStep(self,n){return self.health+n+10;} void 0;");
        peer.bindHostCallable("forward", primary.retainGlobalCallable("primaryStep"));
        LO6RS_TEST_CHECK(std::get<double>(peer.evaluate(program.m_pForward)) == 67);
        LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("lo6rsHost.call('peerStep',actor,2)")) ==
                         57);
        LO6RS_TEST_CHECK(std::get<double>(retained({const_token, 3.0})) == 58);

        CClassDeclarations declarations(
            session_ptr, [&](std::string_view name) { return peer.retainGlobalCallable(name); });
        declarations.allowBase(CNativeDecision::GetStaticClassInfo());
        const auto& cls = declarations.define(
            {std::string(class_name_ptr), std::string(class_name_ptr),
             std::string("NativeDecision"), Array{}, Array{},
             Array{Array{std::string("decide"), std::string("peerRequired")},
                   Array{std::string("native_decision"), std::string("peerDecision")}}});
        decision_ptr = cls.create();
        primary.bind("decision", *decision_ptr);
        auto& decision = dynamic_cast<CNativeDecision&>(*decision_ptr);
        LO6RS_TEST_CHECK(decision.decide(1) == 3);
        LO6RS_TEST_CHECK(decision.nativeDecision(4) == 6);
        LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("decision.native_decision('5.')")) == 7);
        peer.evaluate(program.m_pReplace);
        LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("lo6rsHost.call('peerStep',actor,3)")) ==
                         58);
        LO6RS_TEST_CHECK(decision.nativeDecision(4) == 6);
        // Neither engine's proxy may revive a dead borrowed object.
        ilcpl::CObjectHandle expired;
        {
            CActor temporary;
            primary.bind("expired", temporary);
            peer.bind("expired", temporary);
            expired = session_ptr->nativeHandle(session_ptr->bind(temporary));
        }
        LO6RS_TEST_CHECK(!expired);
        LO6RS_TEST_THROWS(primary.evaluate("expired.health"));
        LO6RS_TEST_THROWS(peer.evaluate(program.m_pExpired));
    }
    LO6RS_TEST_THROWS(retained({token, 2.0}));
    LO6RS_TEST_THROWS(primary.evaluate("lo6rsHost.call('peerStep',actor,2)"));
    LO6RS_TEST_THROWS(dynamic_cast<CNativeDecision&>(*decision_ptr).nativeDecision(4));
    LO6RS_TEST_THROWS(primary.evaluate("decision.decide(1)"));
    LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("actor.health")) == 55);
    LO6RS_TEST_CHECK(handle && session_ptr->nativeHandle(token).id() == handle.id());
}
#ifdef LO6RS_TEST_NODE
// Exercise the independent ILCPL binding, not just another LO6RS adapter.
// Its opaque object proxy carries the same native handle as the LO6RS realm.
void independent_node_boundary() {
    auto session_ptr = std::make_shared<CSession>();
    auto binding =
        ilcpl::node::CBinding::create(g_pTestEnv, session_ptr->nativeObjectRegistryOwner());
    LO6RS_TEST_CHECK(binding);
    CActor actor;
    const auto token = session_ptr->bind(actor);
    const auto handle = session_ptr->nativeHandle(token);
    napi_value proxy_ptr{}, exported_ptr{}, global_ptr{}, returned_ptr{};
    LO6RS_TEST_CHECK(binding->write(handle, proxy_ptr));
    node_check(napi_get_global(g_pTestEnv, &global_ptr));
    ilcpl::CCallableHandle exported;
    {
        CTestEngine primary(*session_ptr);
        primary.bind("actor", actor);
        primary.evaluate(
            "function echoActor(self){self.health=self.health-1;return self;} void 0;");
        exported = export_native_callable(session_ptr, primary.retainGlobalCallable("echoActor"));
        LO6RS_TEST_CHECK(binding->write(exported, exported_ptr));
        node_check(
            napi_call_function(g_pTestEnv, global_ptr, exported_ptr, 1, &proxy_ptr, &returned_ptr));
        const auto returned = binding->read(returned_ptr);
        LO6RS_TEST_CHECK(returned && returned.m_value);
        LO6RS_TEST_CHECK(std::get<ilcpl::CObjectHandle>(*returned.m_value).id() == handle.id());
        LO6RS_TEST_CHECK(actor.m_health == 74);
        LO6RS_TEST_CHECK(
            std::get<CObjectToken>(from_native_boundary(*session_ptr, *returned.m_value)) == token);
        // The reverse direction uses an actual function captured by the
        // independent binding, then imported into the LO6RS host directory.
        napi_value source_ptr{}, function_ptr{};
        node_check(napi_create_string_utf8(g_pTestEnv, "(function(n){return n+10;})",
                                           NAPI_AUTO_LENGTH, &source_ptr));
        node_check(napi_run_script(g_pTestEnv, source_ptr, &function_ptr));
        auto captured = binding->capture(function_ptr);
        LO6RS_TEST_CHECK(captured);
        primary.bindHostCallable("nativeForward", import_native_callable(session_ptr, captured));
        LO6RS_TEST_CHECK(std::get<double>(primary.evaluate("lo6rsHost.call('nativeForward',5)")) ==
                         15);
        // Read-only neutral handles must remain read-only after projection.
        LO6RS_TEST_CHECK(binding->write(handle.asConst(), proxy_ptr));
        LO6RS_TEST_CHECK(napi_call_function(g_pTestEnv, global_ptr, exported_ptr, 1, &proxy_ptr,
                                            &returned_ptr) == napi_pending_exception);
        napi_value exception_ptr{};
        node_check(napi_get_and_clear_last_exception(g_pTestEnv, &exception_ptr));
        LO6RS_TEST_CHECK(actor.m_health == 74);
    }
    const ilcpl::BoundaryValue arguments[]{handle};
    LO6RS_TEST_CHECK(ilcpl::invoke_callable(exported, arguments).m_error ==
                     ilcpl::InvocationError::SCRIPT_EXCEPTION);
    session_ptr.reset();
    LO6RS_TEST_CHECK(ilcpl::invoke_callable(exported, arguments).m_error ==
                     ilcpl::InvocationError::INVALID_CALLABLE);
}
#endif
} // namespace

void shared_engine_calls() {
#ifdef LO6RS_TEST_NODE
    independent_node_boundary();
#endif
#ifdef LO6RS_TEST_SHARED_DUKTAPE
    shared_pair<CDuktapeEngine>(JS_PROGRAM, "CrossDuktapeDecision");
#endif
#ifdef LO6RS_TEST_SHARED_LUA
    shared_pair<CLuaEngine>(LUA_PROGRAM, "CrossLuaDecision");
#endif
    std::cout << "Shared ILCPL engine identities, callbacks and generated dispatch: PASS\n";
}
