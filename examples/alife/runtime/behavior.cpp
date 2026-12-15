/** @file
 * @brief Built-in logical behavior classes and callable resolution.
 */
#include "runtime/behavior.hpp"
#include "support.hpp"
#ifdef LO6RS_ALIFE_JS
#include "javascript_behavior.hpp"
#endif

namespace alife {
const CBehaviorDefinition* behavior_definition(std::string_view name, bool human_bool) {
    for (const auto& definition : BEHAVIOR_DEFINITIONS)
        if (name == (human_bool ? definition.m_pHuman : definition.m_pProgrammatic))
            return &definition;
    return nullptr;
}
CBehaviorHost::Declarations::CallableResolver
CBehaviorHost::nativeResolver(const std::shared_ptr<scripting::CSession>& session) {
    using namespace scripting;
    return [weak_ptr = std::weak_ptr(session)](std::string_view name) -> CSession::Callable {
        require(name == "hunt" || name == "graze", "unknown behavior callable");
        return [weak_ptr, hunter_bool = name == "hunt"](const Array& args) -> CValue {
            auto active_ptr = weak_ptr.lock();
            require(bool(active_ptr), "expired behavior session");
            auto self = std::get<CObjectToken>(args.at(0));
            const auto energy = std::get<double>(active_ptr->get(self, "energy"));
            const auto threshold = std::get<double>(active_ptr->get(self, "threshold"));
            return energy >= threshold &&
                   (!hunter_bool || std::get<bool>(active_ptr->get(self, "patient")));
        };
    };
}
CBehaviorHost::Declarations::CallableResolver
CBehaviorHost::resolver(bool javascript_bool, const std::shared_ptr<scripting::CSession>& session) {
    if (!javascript_bool)
        return nativeResolver(session);
#ifdef LO6RS_ALIFE_JS
    return javascript_behavior_resolver(session);
#else
    throw std::invalid_argument("JavaScript behavior adapter not built");
#endif
}
void allow_behavior_types(scripting::CClassDeclarations& declarations) {
    using namespace scripting;
    declarations.allowType<int>(
        "energy", [](CSession& session, const std::optional<CValue>& value) {
            auto type_ptr = integer_type<int>(0, 100);
            return value ? integer_type<int>(
                               0, 100,
                               lo6rs::memory::any_cast<int>(session.decodeValue(*type_ptr, *value)))
                         : type_ptr;
        });
    declarations.allowType<bool>("flag", [](CSession& session, const std::optional<CValue>& value) {
        return value ? boolean_type(lo6rs::memory::any_cast<bool>(
                           session.decodeValue(*boolean_type(), *value)))
                     : boolean_type();
    });
}
CBehaviorHost::CBehaviorHost(bool javascript_bool)
    : m_declarations(m_pSession, resolver(javascript_bool, m_pSession)) {
    using namespace scripting;
    m_declarations.allowBase(CCreature::GetStaticClassInfo());
    allow_behavior_types(m_declarations);
}
const CClassInfo& CBehaviorHost::ensure(const CBehaviorDefinition& definition) {
    using namespace scripting;
    for (auto cls_ptr : class_registry())
        if (cls_ptr->name().m_programmatic == definition.m_pProgrammatic)
            return *cls_ptr;
    Array properties{
        CValue(Array{std::string("threshold"), std::string("Movement threshold"),
                     std::string("energy"), Array{double(definition.m_threshold)},
                     Array{CValue(Array{std::string("units"), std::string("energy")})}})};
    if (definition.m_bPredator)
        properties.push_back(Array{std::string("patient"), std::string("Patient"),
                                   std::string("flag"), Array{true}, Array{}});
    return m_declarations.define(Array{
        std::string(definition.m_pProgrammatic), std::string(definition.m_pHuman),
        std::string(CCreature::GetStaticClassInfo().name().m_programmatic), properties,
        Array{CValue(Array{std::string("behavior_family"), std::string(definition.m_pCallable)})},
        Array{
            CValue(Array{std::string("permits_movement"), std::string(definition.m_pCallable)})}});
}
// Command-scoped, non-owning pointer. No provider is required for native play.
CBehaviorHost* g_pBehaviorHost = nullptr;
} // namespace alife
