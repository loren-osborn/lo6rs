/** @file
 * @brief Native and logical creature construction and role selection.
 */
#include "simulation/rules.hpp"

namespace alife {
std::shared_ptr<Creature> create(bool hunter, const CClassInfo* runtime) {
    auto c = runtime ? std::dynamic_pointer_cast<Creature>(memory::share(runtime->create()))
                     : memory::make_shared<Creature>();
    require(bool(c), "invalid creature factory");
    c->set_type(living_types().find_canonical_id(hunter ? "hunter" : "grazer"));
    return c;
}
bool hunter(const Creature& creature) {
    return creature.living_type->predator;
}
} // namespace alife
