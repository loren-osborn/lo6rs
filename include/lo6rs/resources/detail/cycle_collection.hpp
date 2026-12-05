/** @file
 * @brief Sparse trial deletion for catalogs permitting same-list cycles.
 */
#pragma once
#include <lo6rs/resources/list.hpp>

namespace lo6rs::resources::catalog_detail {
/// Subtract counted internal edges, then trace from the remaining external roots.
/// The caller supplies published residents and a nonmutating edge enumerator.
/// No payload is destroyed until this entire calculation succeeds.
template <class Edges>
memory::Vector<std::int32_t> unreachable_residents(const CResourceList& list,
                                                   const memory::Vector<std::int32_t>& residents,
                                                   Edges edges) {
    struct CTrial {
        std::uint32_t count;
        memory::Vector<std::int32_t> edges;
        bool marked = false;
    };
    // Keep sparse counts for residents and their targets, including unloaded
    // targets. The number of tombstones does not determine scratch space.
    memory::UnorderedMap<std::int32_t, CTrial> trial;
    trial.reserve(residents.size());
    for (auto i : residents)
        trial.emplace(i, CTrial{list.count(i), {}});
    for (auto i : residents)
        edges(i, [&](auto d) {
            if (!list.valid_id(d))
                throw std::logic_error("inconsistent same-list edge visitor");
            auto& target = trial.try_emplace(d, CTrial{list.count(d), {}}).first->second;
            if (!target.count)
                throw std::logic_error("inconsistent same-list edge visitor");
            --target.count;
            trial.at(i).edges.push_back(d);
        });
    memory::Vector<std::int32_t> work;
    for (auto& [id, node] : trial)
        if (node.count) {
            node.marked = true;
            work.push_back(id);
        }
    while (!work.empty()) {
        auto i = work.back();
        work.pop_back();
        for (auto d : trial.at(i).edges) {
            auto& node = trial.at(d);
            if (!node.marked) {
                node.marked = true;
                work.push_back(d);
            }
        }
    }
    memory::Vector<std::int32_t> doomed;
    for (auto i : residents)
        if (!trial.at(i).marked)
            doomed.push_back(i);
    return doomed;
}
} // namespace lo6rs::resources::catalog_detail
