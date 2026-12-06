#include <lo6rs/lua.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/tree.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#define LO6RS_TEST_CHECK(...)                                                                      \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define LO6RS_TEST_THROWS(...)                                                                     \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        LO6RS_TEST_CHECK(caught);                                                                  \
    } while (false)
struct CActor : CObject {
    int energy = 75;
    CActor* target = nullptr;
    std::uint8_t status = 1;
    std::vector<std::optional<int>> values{1, std::nullopt, 3};
    int gain(int n) {
        return energy += n;
    }
    int pick(int) const {
        return 1;
    }
    int pick(double) const {
        return 2;
    }
    int nativeAdd(int n) const {
        return n + 2;
    }
    LO6RS_DECLARE_CLASS(CActor, CObject);
};
LO6RS_BEGIN_CLASS_NAMED(CActor, "Actor", "Actor")
LO6RS_PROPERTY(energy, "Energy", integer_type<int>(0, 100));
LO6RS_PROPERTY(target, "Target", object_pointer_type<CActor>());
LO6RS_PROPERTY(status, "Status",
               bitfield_type<std::uint8_t>({{{"enabled", "Enabled"}, 0, 1, boolean_type(true)},
                                            {{"bias", "Bias"}, 1, 3, integer_type<int>(-4, 3)}}));
LO6RS_PROPERTY(values, "Values",
               sequence_type<std::optional<int>>(optional_type<int>(integer_type<int>(0, 10))));
LO6RS_METHOD(gain, "Gain", integer_type<int>(), integer_type<int>(0, 10));
LO6RS_METHOD_NAMED("pick", "Pick", static_cast<int (CActor::*)(int) const>(&CActor::pick),
                   integer_type<int>(), integer_type<int>());
LO6RS_NATIVE_METHOD_NAMED("pick", "Pick",
                          static_cast<int (CActor::*)(double) const>(&CActor::pick));
LO6RS_NATIVE_METHOD_NAMED("native_add", "Native add", &CActor::nativeAdd,
                          native_parameter<int>("n", 3));
LO6RS_END_CLASS()
int main() {
    try {
        CSession session;
        CSession::Callable retained;
        CActor a, b;
        a.target = &b;
        {
            CLuaEngine engine(session);
            engine.bind("a", a);
            engine.bind("b", b);
            engine.bind("constant", static_cast<const CActor&>(a));
            LO6RS_TEST_THROWS(engine.bind("lo6rsNull", a));
            engine.evaluate("lo6rsBitfield.set(a, 'status', 'bias', -2)");
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate(
                                 "return lo6rsBitfield.get(a, 'status', 'bias')")) == -2);
            LO6RS_TEST_THROWS(engine.evaluate("lo6rsBitfield.set(a, 'status', 'bias', 4)"));
            LO6RS_TEST_THROWS(
                engine.evaluate("lo6rsBitfield.set(constant, 'status', 'enabled', false)"));
            LO6RS_TEST_CHECK(std::get<bool>(
                engine.evaluate("return lo6rsBitfield.get(a, 'status', 'enabled')")));
            engine.evaluate("lo6rsGeneric.add(a, 'Future field', '42')");
            LO6RS_TEST_CHECK(std::get<std::string>(engine.evaluate(
                                 "return lo6rsGeneric.get(constant, 'Future field')")) == "42");
            LO6RS_TEST_THROWS(engine.evaluate("lo6rsGeneric.set(constant, 'Future field', '43')"));
            engine.evaluate("lo6rsGeneric.erase(a, 'Future field')");
            LO6RS_TEST_CHECK(std::get<bool>(engine.evaluate("return #lo6rsGeneric.keys(a) == 0")));
            LO6RS_TEST_CHECK(std::get<bool>(engine.evaluate("return a.target == b")));
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("a.energy = 20; return a:gain(3)")) ==
                             23);
            LO6RS_TEST_THROWS(engine.evaluate("a.energy = 101"));
            LO6RS_TEST_THROWS(engine.evaluate("constant.energy = 4"));
            LO6RS_TEST_THROWS(engine.evaluate("constant:gain(1)"));
            // Qualify ILCPL dispatch even in a Lua-only configuration.
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:pick('56.')")) == 1);
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:pick('56.0')")) == 2);
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:pick(56.25)")) == 2);
            LO6RS_TEST_THROWS(engine.evaluate("return a:pick(56)"));
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:native_add()")) == 5);
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:native_add('4.')")) == 6);
            LO6RS_TEST_THROWS(engine.evaluate("return a:native_add('4.0')"));
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:gain('0.')")) == 23);
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a:gain(1/256)")) == 23);
            LO6RS_TEST_THROWS(engine.evaluate("return a:gain('0.0')"));
            LO6RS_TEST_THROWS(engine.evaluate("a.energy='23'"));
            LO6RS_TEST_CHECK(a.energy == 23);
            LO6RS_TEST_CHECK(std::get<bool>(
                engine.evaluate("return a.values[2] == lo6rsNull and #a.values == 3")));
            engine.evaluate("a.values = {4, lo6rsNull, 2}; a.target = nil");
            LO6RS_TEST_CHECK(a.values == (std::vector<std::optional<int>>{4, std::nullopt, 2}) &&
                             !a.target);
            LO6RS_TEST_THROWS(engine.evaluate("a.values = {[1]=1, [3]=2}"));
            LO6RS_TEST_THROWS(engine.evaluate("a.values = {1, extra=2}"));
            LO6RS_TEST_THROWS(engine.evaluate("local t={}; t[1]=t; return t"));
            LO6RS_TEST_THROWS(engine.evaluate("return 9007199254740993"));
            LO6RS_TEST_THROWS(engine.evaluate("return setmetatable({1}, {})"));
            engine.bindHostCallable("sum", [](const Array& a) -> CValue {
                return std::get<double>(a.at(0)) + std::get<double>(a.at(1));
            });
            LO6RS_TEST_CHECK(
                std::get<double>(engine.evaluate("return lo6rsHost.call('sum', 4, 5)")) == 9);
            LO6RS_TEST_THROWS(engine.evaluate("return lo6rsHost.call('missing')"));
            engine.bindHostCallable("nativeCounter", [n = 0](const Array&) mutable -> CValue {
                return static_cast<double>(++n);
            });
            LO6RS_TEST_CHECK(
                std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 1);
            LO6RS_TEST_CHECK(
                std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 2);
            LO6RS_TEST_THROWS(engine.bindHostCallable("nativeCounter",
                                                      [](const Array&) -> CValue { return {}; }));
            LO6RS_TEST_CHECK(
                std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 3);
            engine.bindHostCallable("registerMore", [&engine](const Array&) -> CValue {
                for (int i = 0; i < 256; ++i)
                    engine.bindHostCallable("extra" + std::to_string(i),
                                            [](const Array&) -> CValue { return {}; });
                return {};
            });
            engine.evaluate("lo6rsHost.call('registerMore')");
            LO6RS_TEST_CHECK(
                std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 4);
            engine.evaluate("local n=0; function counter() n=n+1; return n end");
            LO6RS_TEST_CHECK(engine.hasGlobalCallable("counter"));
            retained = engine.retainGlobalCallable("counter");
            LO6RS_TEST_CHECK(std::get<double>(retained({})) == 1);
            engine.evaluate("counter=nil; collectgarbage()");
            LO6RS_TEST_CHECK(std::get<double>(retained({})) == 2);
            LO6RS_TEST_THROWS(engine.retainGlobalCallable("counter"));
            LO6RS_TEST_CHECK(!engine.hasGlobalCallable("counter"));
            engine.evaluate("function add(x,y) return x+y end");
            LO6RS_TEST_CHECK(std::get<double>(engine.callGlobal("add", {2.0, 3.0})) == 5);
            // Weak table observes the engine root without itself retaining it.
            engine.evaluate(
                "function rooted() return 1 end; weak=setmetatable({rooted},{__mode='v'})");
            auto root = engine.retainGlobalCallable("rooted");
            auto copy = root;
            engine.evaluate("rooted=nil; collectgarbage()");
            root = {};
            LO6RS_TEST_CHECK(std::get<bool>(engine.evaluate("return weak[1] ~= nil")));
            copy = {};
            LO6RS_TEST_CHECK(
                std::get<bool>(engine.evaluate("collectgarbage(); return weak[1] == nil")));
            // A script's global metatable must not execute outside pcall.
            engine.evaluate("setmetatable(_G,{__index=function() error('unexpected global lookup') "
                            "end, __newindex=function() error('unexpected global write') end})");
            LO6RS_TEST_CHECK(!engine.hasGlobalCallable("absent"));
            LO6RS_TEST_THROWS(engine.callGlobal("absent", {}));
            engine.bind("another", a);
            LO6RS_TEST_CHECK(std::get<bool>(engine.evaluate("return another == a")));
            engine.evaluate("setmetatable(_G,nil)");
            LO6RS_TEST_THROWS(engine.evaluate("error('deliberate')"));
            {
                CActor temporary;
                engine.bind("expired", temporary);
            }
            LO6RS_TEST_THROWS(engine.evaluate("return expired.energy"));
            LO6RS_TEST_CHECK(std::get<double>(engine.evaluate("return a.energy")) == 23);
        }
        LO6RS_TEST_THROWS(retained({}));
        std::cout
            << "Lua adapter reflection, validation, dense arrays, callbacks and lifetime: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
