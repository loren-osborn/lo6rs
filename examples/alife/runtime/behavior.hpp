/** @file
 * @brief Command-scoped native or scripted behavior declaration host.
 */
#pragma once
#include "model/creature.hpp"
#include <lo6rs/script_class_declarations.hpp>

namespace alife {
// Two logical creature layouts, one compiled bridge, and no engine types in
// the simulation. The optional adapter supplies only a callable resolver.
struct BehaviorDefinition {
    const char* m_pProgrammatic;
    const char* m_pHuman;
    const char* callable;
    int threshold;
    bool predator;
};
inline constexpr BehaviorDefinition behavior_definitions[] = {
    {"ALifeCautiousGrazer", "Cautious grazer", "graze", 24, false},
    {"ALifePatientHunter", "Patient hunter", "hunt", 30, true}};
const BehaviorDefinition* behavior_definition(std::string_view name, bool human);
// Both hosts use the same bounded energy and flag default conversion.
void allow_behavior_types(scripting::CClassDeclarations& declarations);
class BehaviorHost {
    using Declarations = scripting::CClassDeclarations;
    std::shared_ptr<scripting::CSession> m_pSession = std::make_shared<scripting::CSession>();
    Declarations declarations_;
    static Declarations::CallableResolver
    native_resolver(const std::shared_ptr<scripting::CSession>& session);
    static Declarations::CallableResolver
    resolver(bool javascript, const std::shared_ptr<scripting::CSession>& session);

public:
    explicit BehaviorHost(bool javascript);
    const CClassInfo& ensure(const BehaviorDefinition& definition);
};
// Borrowed from the one command's owning host. No provider is required for native play.
extern BehaviorHost* behavior_host;
} // namespace alife
