/** @file
 * @brief Built-in logical behavior classes and callable resolution.
 */
#include "runtime/behavior.hpp"
#include "support.hpp"
#ifdef LO6RS_ALIFE_JS
#include "javascript_behavior.hpp"
#endif

namespace alife {
const BehaviorDefinition* behavior_definition(std::string_view name, bool human) {
    for (const auto& definition : behavior_definitions)
        if (name == (human ? definition.human : definition.programmatic))
            return &definition;
    return nullptr;
}
BehaviorHost::Declarations::CallableResolver
BehaviorHost::native_resolver(const std::shared_ptr<scripting::Session>& session) {
    using namespace scripting;
    return [weak = std::weak_ptr(session)](std::string_view name) -> Session::Callable {
        require(name == "hunt" || name == "graze", "unknown behavior callable");
        return [weak, hunter = name == "hunt"](const Array& args) -> Value {
            auto active = weak.lock();
            require(bool(active), "expired behavior session");
            auto self = std::get<ObjectToken>(args.at(0));
            const auto energy = std::get<double>(active->get(self, "energy"));
            const auto threshold = std::get<double>(active->get(self, "threshold"));
            return energy >= threshold &&
                   (!hunter || std::get<bool>(active->get(self, "patient")));
        };
    };
}
BehaviorHost::Declarations::CallableResolver
BehaviorHost::resolver(bool javascript, const std::shared_ptr<scripting::Session>& session) {
    if (!javascript)
        return native_resolver(session);
#ifdef LO6RS_ALIFE_JS
    return javascript_behavior_resolver(session);
#else
    throw std::invalid_argument("JavaScript behavior adapter not built");
#endif
}
void allow_behavior_types(scripting::ClassDeclarations& declarations) {
    using namespace scripting;
    declarations.allow_type<int>(
        "energy", [](Session& session, const std::optional<Value>& value) {
            auto type = integer_type<int>(0, 100);
            return value ? integer_type<int>(
                               0, 100, std::any_cast<int>(session.decode_value(*type, *value)))
                         : type;
        });
    declarations.allow_type<bool>("flag", [](Session& session,
                                              const std::optional<Value>& value) {
        return value ? boolean_type(
                           std::any_cast<bool>(session.decode_value(*boolean_type(), *value)))
                     : boolean_type();
    });
}
BehaviorHost::BehaviorHost(bool javascript)
    : declarations_(session_, resolver(javascript, session_)) {
    using namespace scripting;
    declarations_.allow_base(Creature::static_class_info());
    allow_behavior_types(declarations_);
}
const CClassInfo& BehaviorHost::ensure(const BehaviorDefinition& definition) {
    using namespace scripting;
    for (auto cls : class_registry())
        if (cls->name().programmatic == definition.programmatic)
            return *cls;
    Array properties{
        Value(Array{std::string("threshold"), std::string("Movement threshold"),
                    std::string("energy"), Array{double(definition.threshold)},
                    Array{Value(Array{std::string("units"), std::string("energy")})}})};
    if (definition.predator)
        properties.push_back(Array{std::string("patient"), std::string("Patient"),
                                   std::string("flag"), Array{true}, Array{}});
    return declarations_.define(Array{
        std::string(definition.programmatic), std::string(definition.human),
        std::string(Creature::static_class_info().name().programmatic), properties,
        Array{Value(Array{std::string("behavior_family"), std::string(definition.callable)})},
        Array{
            Value(Array{std::string("permits_movement"), std::string(definition.callable)})}});
}
// Command-scoped, non-owning pointer. No provider is required for native play.
BehaviorHost* behavior_host = nullptr;
} // namespace alife
