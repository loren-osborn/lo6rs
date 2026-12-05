/** @file
 * @brief Command-scoped native or scripted behavior declaration host.
 */
#pragma once
#include "model/creature.hpp"
#include <lo6rs/script_class_declarations.hpp>

namespace alife {
// Two logical creature layouts, one compiled bridge, and no engine types in
// the simulation. The optional adapter supplies only a callable resolver.
struct CBehaviorDefinition {
    const char* m_pProgrammatic;
    const char* m_pHuman;
    const char* m_pCallable;
    int m_threshold;
    bool m_bPredator;
};
inline constexpr CBehaviorDefinition behavior_definitions[] = {
    {"ALifeCautiousGrazer", "Cautious grazer", "graze", 24, false},
    {"ALifePatientHunter", "Patient hunter", "hunt", 30, true}};
const CBehaviorDefinition* behavior_definition(std::string_view name, bool human_bool);
// Both hosts use the same bounded energy and flag default conversion.
void allow_behavior_types(scripting::CClassDeclarations& declarations);
class CBehaviorHost {
    using Declarations = scripting::CClassDeclarations;
    std::shared_ptr<scripting::CSession> m_pSession = std::make_shared<scripting::CSession>();
    Declarations m_declarations;
    static Declarations::CallableResolver
    native_resolver(const std::shared_ptr<scripting::CSession>& session);
    static Declarations::CallableResolver
    resolver(bool javascript_bool, const std::shared_ptr<scripting::CSession>& session);

public:
    explicit CBehaviorHost(bool javascript_bool);
    const CClassInfo& ensure(const CBehaviorDefinition& definition);
};
// Borrowed from the one command's owning host. No provider is required for native play.
extern CBehaviorHost* g_pBehaviorHost;
} // namespace alife
