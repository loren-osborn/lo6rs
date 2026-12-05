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
        std::uint32_t m_count;
        memory::Vector<std::int32_t> m_edges;
        bool m_bMarked = false;
    };
    // Keep sparse counts for residents and their targets, including unloaded
    // targets. The number of tombstones does not determine scratch space.
    memory::UnorderedMap<std::int32_t, CTrial> trial;
    trial.reserve(residents.size());
    for (auto i : residents)
        trial.emplace(i, CTrial{list.count(i), {}});
    for (auto i : residents)
        edges(i, [&](auto d) {
            if (!list.validId(d))
                throw std::logic_error("inconsistent same-list edge visitor");
            auto& target = trial.try_emplace(d, CTrial{list.count(d), {}}).first->second;
            if (!target.m_count)
                throw std::logic_error("inconsistent same-list edge visitor");
            --target.m_count;
            trial.at(i).m_edges.push_back(d);
        });
    memory::Vector<std::int32_t> work;
    for (auto& [id, node] : trial)
        if (node.m_count) {
            node.m_bMarked = true;
            work.push_back(id);
        }
    while (!work.empty()) {
        auto i = work.back();
        work.pop_back();
        for (auto d : trial.at(i).m_edges) {
            auto& node = trial.at(d);
            if (!node.m_bMarked) {
                node.m_bMarked = true;
                work.push_back(d);
            }
        }
    }
    memory::Vector<std::int32_t> doomed;
    for (auto i : residents)
        if (!trial.at(i).m_bMarked)
            doomed.push_back(i);
    return doomed;
}
} // namespace lo6rs::resources::catalog_detail
