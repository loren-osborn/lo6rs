#include "fixture.hpp"

void custom_values(CTestEngine& js) {
    CSession session;
    session.register_value_conversion<CPoint>(
        [](const CPoint& p) -> CValue { return Array{double(p.x), double(p.y)}; },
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
    CHECK(std::get<bool>(
        custom.evaluate("marker.point[0]===3 && marker.point[1]===4 && marker!==readonly")));
    CHECK(std::get<double>(custom.evaluate("marker.point=[5,6]; readonly.point[1]")) == 6);
    CHECK(marker.point.x == 5 && marker.point.y == 6);
    THROWS(custom.evaluate("marker.point=[1.5,2]"));
    THROWS(custom.evaluate("readonly.point=[1,2]"));
    CHECK(marker.point.x == 5 && marker.point.y == 6);
    CHECK(std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker).length===0")));
    CHECK(std::get<std::string>(
              custom.evaluate("lo6rsGeneric.add(marker,'Future field','[1; 2;]'); "
                              "lo6rsGeneric.get(readonly,'Future field')")) == "[1; 2;]");
    CHECK(std::get<bool>(custom.evaluate("lo6rsGeneric.keys(marker)[0]==='Future field'")));
    THROWS(custom.evaluate("lo6rsGeneric.add(marker,'Point','5')"));
    THROWS(custom.evaluate("lo6rsGeneric.set(marker,'Future field','3; injected')"));
    THROWS(custom.evaluate("lo6rsGeneric.set(readonly,'Future field','7')"));
    THROWS(custom.evaluate("lo6rsGeneric.erase(readonly,'Future field')"));
    THROWS(custom.evaluate("lo6rsGeneric.add(readonly,'Extra','5')"));
    THROWS(custom.evaluate("lo6rsGeneric.get({},'Future field')"));
    CHECK(session.genericGet(session.bind(marker), "Future field") == "[1; 2;]");
    CHECK(std::get<std::string>(custom.evaluate("lo6rsGeneric.set(marker,'Future field','42'); "
                                                "lo6rsGeneric.get(marker,'Future field')")) ==
          "42");
    CHECK(std::get<bool>(custom.evaluate(
        "lo6rsGeneric.erase(marker,'Future field'); lo6rsGeneric.keys(marker).length===0")));
    CHECK(!marker.genericData());
    THROWS(custom.bind("lo6rsGeneric", marker));
    THROWS(js.evaluate("lo6rsGeneric.keys(dying)"));
    custom.evaluate("function add(a,b){return a+b;} function vector(a){return [a,a+1];} function "
                    "fail(){throw new Error('test');} function identity(a){return a;}");
    std::vector<CParameter> signature{
        {integer_type<int>(0, 10), Passing::VALUE, "a", {}},
        {integer_type<int>(0, 10), Passing::VALUE, "b", lo6rs::memory::any(3)}};
    CHECK(lo6rs::memory::any_cast<int>(
              session.invokeCallable([&](const Array& a) { return custom.call_global("add", a); },
                                      *integer_type<int>(0, 20), signature, {4})) == 7);
    CHECK(std::get<Array>(custom.call_global("vector", {3.0})).size() == 2);
    CHECK(std::get<CObjectToken>(custom.call_global("identity", {session.bind(marker)})) ==
          session.bind(marker));
    THROWS(custom.call_global("fail", {}));
    THROWS(custom.call_global("absent", {}));
    THROWS(custom.call_global("__lo6rs_call", {}));
    CHECK(std::get<double>(custom.call_global("add", {2.0, 3.0})) == 5);
    custom.evaluate("function decision(energy){return energy<10?1:2;}");
    CScriptDecision scripted(session, custom);
    const CNativeDecision& native = scripted;
    CHECK(native.decide(5) == 1 && native.decide(20) == 2);
    CHECK(lo6rs::memory::any_cast<int>(native.classInfo().method("decide").invoke(native, {5})) ==
          1);
    THROWS(native.decide(101));
    custom.evaluate("decision=function(){return 999;}; void 0;");
    THROWS(native.decide(5));
    CHECK(!scripted.classInfo().constructible());
}
