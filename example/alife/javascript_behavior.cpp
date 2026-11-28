#include "javascript_behavior.hpp"
#include <lo6rs/duktape.hpp>

namespace alife {
lo6rs::scripting::ClassDeclarations::CallableResolver
javascript_behavior_resolver(const std::shared_ptr<lo6rs::scripting::Session>& session) {
    using namespace lo6rs::scripting;
    auto engine = std::make_shared<DuktapeEngine>(*session);
    engine->evaluate(R"JS(
        function graze(self) { return self.energy >= self.threshold; }
        function hunt(self) { return self.energy >= self.threshold && self.patient; }
    )JS");
    // The resolver owns the adapter for the command's duration. Published class
    // implementations use weak handles, not an engine owned by the registry.
    return [engine](std::string_view name) -> Session::Callable {
        return engine->retain_global_callable(name);
    };
}
} // namespace alife
