/** @file
 * @brief Native and logical creature construction and role selection.
 */
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<CCreature> create(bool hunter_bool, const CClassInfo* runtime_ptr) {
    auto c_ptr = runtime_ptr
                     ? std::dynamic_pointer_cast<CCreature>(memory::share(runtime_ptr->create()))
                     : memory::make_shared<CCreature>();
    require(bool(c_ptr), "invalid creature factory");
    c_ptr->setType(living_types().findCanonicalId(hunter_bool ? "hunter" : "grazer"));
    return c_ptr;
}
bool hunter(const CCreature& creature) {
    return creature.m_livingType->m_bPredator;
}
} // namespace alife
