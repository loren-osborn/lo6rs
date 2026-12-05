#include "javascript_behavior.hpp"
#include "javascript_engine.hpp"

namespace alife {
lo6rs::scripting::CClassDeclarations::CallableResolver
javascript_behavior_resolver(const std::shared_ptr<lo6rs::scripting::CSession>& session) {
    using namespace lo6rs::scripting;
    auto engine = make_javascript_engine(*session);
#ifdef LO6RS_ALIFE_LUA
    engine->evaluate(R"LUA(
        function graze(self) return self.energy >= self.threshold end
        function hunt(self) return self.energy >= self.threshold and self.patient end
    )LUA");
#else
    engine->evaluate(R"JS(
        function graze(self) { return self.energy >= self.threshold; }
        function hunt(self) { return self.energy >= self.threshold && self.patient; }
    )JS");
#endif
    // The resolver owns the adapter for the command's duration. Published class
    // implementations use weak handles, not an engine owned by the registry.
    return [engine](std::string_view name) -> CSession::Callable {
        return engine->retain_global_callable(name);
    };
}
} // namespace alife
