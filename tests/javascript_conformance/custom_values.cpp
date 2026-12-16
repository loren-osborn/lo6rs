#include "fixture.hpp"

void custom_values(CTestEngine& js) {
    CSession session;
    session.registerValueConversion<CPoint>(
        [](const CPoint& p) -> CValue { return Array{double(p.m_x), double(p.m_y)}; },
        [](const CValue& v) {
            auto& a = std::get<Array>(v);
            if (a.size() != 2)
                throw std::invalid_argument("point shape");
            auto integer = [](const CValue& v) {
                auto n = std::get<double>(v);
                if (!std::isfinite(n) || std::trunc(n) != n || n < 0 || n > 100)
                    throw std::invalid_argument("point coordinate");
                return static_cast<int>(n);
            };
            return CPoint{integer(a[0]), integer(a[1])};
        });
    CTestEngine custom(session);
    CMarker marker;
    custom.bind("marker", marker);
    custom.bind("readonly", std::as_const(marker));
    LO6RS_TEST_CHECK(std::get<bool>(
        custom.evaluate("marker.point[0]===3 && marker.point[1]===4 && marker!==readonly")));
    LO6RS_TEST_CHECK(std::get<double>(custom.evaluate("marker.point=[5,6]; readonly.point[1]")) ==
                     6);
    LO6RS_TEST_CHECK(marker.m_point.m_x == 5 && marker.m_point.m_y == 6);
    LO6RS_TEST_THROWS(custom.evaluate("marker.point=[1.5,2]"));
    LO6RS_TEST_THROWS(custom.evaluate("readonly.point=[1,2]"));
    LO6RS_TEST_CHECK(marker.m_point.m_x == 5 && marker.m_point.m_y == 6);
    LO6RS_TEST_CHECK(std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker).length===0")));
    LO6RS_TEST_CHECK(std::get<std::string>(custom.evaluate(
                         "lo6rsGeneric.add(marker,'Future field','[1; 2;]'); "
                         "lo6rsGeneric.get(readonly,'Future field')")) == "[1; 2;]");
    LO6RS_TEST_CHECK(
        std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker)[0]==='Future field'")));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.add(marker,'Point','5')"));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.set(marker,'Future field','3; injected')"));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.set(readonly,'Future field','7')"));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.erase(readonly,'Future field')"));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.add(readonly,'Extra','5')"));
    LO6RS_TEST_THROWS(custom.evaluate("lo6rsGeneric.get({},'Future field')"));
    LO6RS_TEST_CHECK(session.genericGet(session.bind(marker), "Future field") == "[1; 2;]");
    LO6RS_TEST_CHECK(
        std::get<std::string>(custom.evaluate("lo6rsGeneric.set(marker,'Future field','42'); "
                                              "lo6rsGeneric.get(marker,'Future field')")) == "42");
    LO6RS_TEST_CHECK(std::get<bool>(custom.evaluate(
        "lo6rsGeneric.erase(marker,'Future field'); lo6rsGeneric.keys(marker).length===0")));
    LO6RS_TEST_CHECK(!marker.genericData());
    LO6RS_TEST_THROWS(custom.bind("lo6rsGeneric", marker));
    LO6RS_TEST_THROWS(js.evaluate("lo6rsGeneric.keys(dying)"));
    custom.evaluate("function add(a,b){return a+b;} function vector(a){return [a,a+1];} function "
                    "fail(){throw new Error('test');} function identity(a){return a;}");
    std::vector<CParameter> signature{
        {integer_type<int>(0, 10), Passing::VALUE, "a", {}},
        {integer_type<int>(0, 10), Passing::VALUE, "b", lo6rs::memory::any(3)}};
    LO6RS_TEST_CHECK(lo6rs::memory::any_cast<int>(session.invokeCallable(
                         [&](const Array& a) { return custom.callGlobal("add", a); },
                         *integer_type<int>(0, 20), signature, {4})) == 7);
    LO6RS_TEST_CHECK(std::get<Array>(custom.callGlobal("vector", {3.0})).size() == 2);
    LO6RS_TEST_CHECK(std::get<CObjectToken>(custom.callGlobal(
                         "identity", {session.bind(marker)})) == session.bind(marker));
    LO6RS_TEST_THROWS(custom.callGlobal("fail", {}));
    LO6RS_TEST_THROWS(custom.callGlobal("absent", {}));
    LO6RS_TEST_THROWS(custom.callGlobal("__lo6rs_call", {}));
    LO6RS_TEST_CHECK(std::get<double>(custom.callGlobal("add", {2.0, 3.0})) == 5);
    custom.evaluate("function decision(energy){return energy<10?1:2;}");
    CScriptDecision scripted(session, custom);
    const CNativeDecision& native = scripted;
    LO6RS_TEST_CHECK(native.decide(5) == 1 && native.decide(20) == 2);
    LO6RS_TEST_CHECK(lo6rs::memory::any_cast<int>(
                         native.GetClassInfo().method("decide").invoke(native, {5})) == 1);
    LO6RS_TEST_THROWS(native.decide(101));
    custom.evaluate("decision=function(){return 999;}; void 0;");
    LO6RS_TEST_THROWS(native.decide(5));
    LO6RS_TEST_CHECK(!scripted.GetClassInfo().constructible());
}
