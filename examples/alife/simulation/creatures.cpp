/** @file
 * @brief Native and logical creature construction and role selection.
 */
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<CCreature> create(bool hunter, const CClassInfo* runtime) {
    auto c = runtime ? std::dynamic_pointer_cast<CCreature>(memory::share(runtime->create()))
                     : memory::make_shared<CCreature>();
    require(bool(c), "invalid creature factory");
    c->set_type(living_types().findCanonicalId(hunter ? "hunter" : "grazer"));
    return c;
}
bool hunter(const CCreature& creature) {
    return creature.m_livingType->m_bPredator;
}
} // namespace alife
