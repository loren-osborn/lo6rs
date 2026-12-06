/** @file
 * @brief Trusted script species registration and command-scoped lookup.
 */
#pragma once
#include "runtime/behavior.hpp"
#include "support.hpp"
#ifdef LO6RS_ALIFE_JS
#include "javascript_engine.hpp"
#endif

namespace alife {
#ifdef LO6RS_ALIFE_JS
// Only explicitly supplied, trusted scripts can publish species. A save's
// class name is never a script filename or permission to execute code.
class CScriptSpeciesHost {
    using Declarations = scripting::CClassDeclarations;
    std::shared_ptr<scripting::CSession> m_pSession = std::make_shared<scripting::CSession>();
    std::shared_ptr<JavaScriptEngine> engine_ = make_javascript_engine(*m_pSession);
    struct CRegistration {
        Declarations declarations;
        std::vector<const CClassInfo*> species;
        bool accepting = true;
    };
    std::shared_ptr<CRegistration> registration_;

public:
    explicit CScriptSpeciesHost(const fs::path& script);
    bool allows(const CClassInfo& cls) const;
    const CClassInfo& find(std::string_view name) const;
};
extern CScriptSpeciesHost* g_pScriptSpeciesHost;
#endif
} // namespace alife
