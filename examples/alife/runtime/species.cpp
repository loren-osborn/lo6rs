/** @file
 * @brief Bounded trusted script evaluation and declaration closure.
 */
#include "runtime/species.hpp"
#include "model/genome.hpp"
#include <fstream>
#include <iterator>
#include <algorithm>

namespace alife {
#ifdef LO6RS_ALIFE_JS
CScriptSpeciesHost::CScriptSpeciesHost(const fs::path& script)
    : registration_(std::make_shared<CRegistration>(
          CRegistration{Declarations(m_pSession,
                                     [weak = std::weak_ptr(engine_)](std::string_view name) {
                                         auto active = weak.lock();
                                         require(bool(active), "expired species engine");
                                         return active->retainGlobalCallable(name);
                                     }),
                        {},
                        true})) {
    using namespace scripting;
    auto& declarations = registration_->declarations;
    declarations.allowBase(CGeneticCreature::GetStaticClassInfo());
    allow_behavior_types(declarations);
    declarations.allowType<Alleles>("alleles", [](CSession&, const std::optional<CValue>& v) {
        require(!v, "alleles use the semantic default [0, 0]");
        return array_type<int, 2>(integer_type<int>(-1, 1));
    });
    engine_->bindHostCallable(
        "defineSpecies", [weak = std::weak_ptr(registration_)](const Array& args) -> CValue {
            auto active = weak.lock();
            require(active && active->accepting, "species declarations are closed");
            require(args.size() == 1, "expected one species declaration");
            const auto& cls = active->declarations.define(std::get<Array>(args.front()));
            active->species.push_back(&cls);
            return std::string(cls.name().m_programmatic);
        });
    require(fs::file_size(script) <= (1u << 20), "species script too large");
    std::ifstream input(script, std::ios::binary);
    require(bool(input), "cannot open species script");
    const std::string source((std::istreambuf_iterator<char>(input)), {});
    try {
        engine_->evaluate(source);
    } catch (...) {
        registration_->accepting = false;
        throw;
    }
    registration_->accepting = false;
    require(!registration_->species.empty(), "script declared no species");
}
bool CScriptSpeciesHost::allows(const CClassInfo& cls) const {
    const auto& species = registration_->species;
    return std::find(species.begin(), species.end(), &cls) != species.end();
}
const CClassInfo& CScriptSpeciesHost::find(std::string_view name) const {
    for (auto cls : registration_->species)
        if (cls->name().m_programmatic == name)
            return *cls;
    throw std::invalid_argument("species not declared by the supplied script");
}
CScriptSpeciesHost* g_pScriptSpeciesHost = nullptr;
#endif
} // namespace alife
