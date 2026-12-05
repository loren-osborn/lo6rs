#include <lo6rs/lua.hpp>
#include <lo6rs/bitfield.hpp>
#include <lo6rs/tree.hpp>
#include <iostream>
using namespace lo6rs;
using namespace lo6rs::scripting;
#define CHECK(...)                                                                                 \
    do {                                                                                           \
        if (!(__VA_ARGS__))                                                                        \
            throw std::runtime_error(#__VA_ARGS__);                                                \
    } while (false)
#define THROWS(...)                                                                                \
    do {                                                                                           \
        bool caught = false;                                                                       \
        try {                                                                                      \
            (void)(__VA_ARGS__);                                                                   \
        } catch (const std::exception&) {                                                          \
            caught = true;                                                                         \
        }                                                                                          \
        CHECK(caught);                                                                             \
    } while (false)
struct CActor : CObject {
    int energy = 75;
    CActor* target = nullptr;
    std::uint8_t status = 1;
    std::vector<std::optional<int>> values{1, std::nullopt, 3};
    int gain(int n) {
        return energy += n;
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
            THROWS(engine.bind("lo6rsNull", a));
            engine.evaluate("lo6rsBitfield.set(a, 'status', 'bias', -2)");
            CHECK(std::get<double>(
                      engine.evaluate("return lo6rsBitfield.get(a, 'status', 'bias')")) == -2);
            THROWS(engine.evaluate("lo6rsBitfield.set(a, 'status', 'bias', 4)"));
            THROWS(engine.evaluate("lo6rsBitfield.set(constant, 'status', 'enabled', false)"));
            CHECK(std::get<bool>(
                engine.evaluate("return lo6rsBitfield.get(a, 'status', 'enabled')")));
            engine.evaluate("lo6rsGeneric.add(a, 'Future field', '42')");
            CHECK(std::get<std::string>(engine.evaluate(
                      "return lo6rsGeneric.get(constant, 'Future field')")) == "42");
            THROWS(engine.evaluate("lo6rsGeneric.set(constant, 'Future field', '43')"));
            engine.evaluate("lo6rsGeneric.erase(a, 'Future field')");
            CHECK(std::get<bool>(engine.evaluate("return #lo6rsGeneric.keys(a) == 0")));
            CHECK(std::get<bool>(engine.evaluate("return a.target == b")));
            CHECK(std::get<double>(engine.evaluate("a.energy = 20; return a:gain(3)")) == 23);
            THROWS(engine.evaluate("a.energy = 101"));
            THROWS(engine.evaluate("constant.energy = 4"));
            THROWS(engine.evaluate("constant:gain(1)"));
            CHECK(a.energy == 23);
            CHECK(std::get<bool>(
                engine.evaluate("return a.values[2] == lo6rsNull and #a.values == 3")));
            engine.evaluate("a.values = {4, lo6rsNull, 2}; a.target = nil");
            CHECK(a.values == (std::vector<std::optional<int>>{4, std::nullopt, 2}) && !a.target);
            THROWS(engine.evaluate("a.values = {[1]=1, [3]=2}"));
            THROWS(engine.evaluate("a.values = {1, extra=2}"));
            THROWS(engine.evaluate("local t={}; t[1]=t; return t"));
            THROWS(engine.evaluate("return 9007199254740993"));
            THROWS(engine.evaluate("return setmetatable({1}, {})"));
            engine.bind_host_callable("sum", [](const Array& a) -> CValue {
                return std::get<double>(a.at(0)) + std::get<double>(a.at(1));
            });
            CHECK(std::get<double>(engine.evaluate("return lo6rsHost.call('sum', 4, 5)")) == 9);
            THROWS(engine.evaluate("return lo6rsHost.call('missing')"));
            engine.bind_host_callable("nativeCounter", [n = 0](const Array&) mutable -> CValue {
                return static_cast<double>(++n);
            });
            CHECK(std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 1);
            CHECK(std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 2);
            THROWS(engine.bind_host_callable("nativeCounter",
                                             [](const Array&) -> CValue { return {}; }));
            CHECK(std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 3);
            engine.bind_host_callable("registerMore", [&engine](const Array&) -> CValue {
                for (int i = 0; i < 256; ++i)
                    engine.bind_host_callable("extra" + std::to_string(i),
                                              [](const Array&) -> CValue { return {}; });
                return {};
            });
            engine.evaluate("lo6rsHost.call('registerMore')");
            CHECK(std::get<double>(engine.evaluate("return lo6rsHost.call('nativeCounter')")) == 4);
            engine.evaluate("local n=0; function counter() n=n+1; return n end");
            CHECK(engine.has_global_callable("counter"));
            retained = engine.retain_global_callable("counter");
            CHECK(std::get<double>(retained({})) == 1);
            engine.evaluate("counter=nil; collectgarbage()");
            CHECK(std::get<double>(retained({})) == 2);
            THROWS(engine.retain_global_callable("counter"));
            CHECK(!engine.has_global_callable("counter"));
            engine.evaluate("function add(x,y) return x+y end");
            CHECK(std::get<double>(engine.call_global("add", {2.0, 3.0})) == 5);
            // Weak table observes the engine root without itself retaining it.
            engine.evaluate(
                "function rooted() return 1 end; weak=setmetatable({rooted},{__mode='v'})");
            auto root = engine.retain_global_callable("rooted");
            auto copy = root;
            engine.evaluate("rooted=nil; collectgarbage()");
            root = {};
            CHECK(std::get<bool>(engine.evaluate("return weak[1] ~= nil")));
            copy = {};
            CHECK(std::get<bool>(engine.evaluate("collectgarbage(); return weak[1] == nil")));
            // A script's global metatable must not execute outside pcall.
            engine.evaluate("setmetatable(_G,{__index=function() error('unexpected global lookup') "
                            "end, __newindex=function() error('unexpected global write') end})");
            CHECK(!engine.has_global_callable("absent"));
            THROWS(engine.call_global("absent", {}));
            engine.bind("another", a);
            CHECK(std::get<bool>(engine.evaluate("return another == a")));
            engine.evaluate("setmetatable(_G,nil)");
            THROWS(engine.evaluate("error('deliberate')"));
            {
                CActor temporary;
                engine.bind("expired", temporary);
            }
            THROWS(engine.evaluate("return expired.energy"));
            CHECK(std::get<double>(engine.evaluate("return a.energy")) == 23);
        }
        THROWS(retained({}));
        std::cout
            << "Lua adapter reflection, validation, dense arrays, callbacks and lifetime: PASS\n";
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
