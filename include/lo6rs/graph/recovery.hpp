/** @file
 * @brief Graph reference discovery and class-wide native base inference.
 */
#pragma once
#include <lo6rs/graph/object_graph.hpp>
#include <lo6rs/graph/identity.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>
#include <lo6rs/detail/recovery_scan.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/formats/graph_table.hpp>

namespace lo6rs::serialization::detail {
// Inspect only the built-in structural descriptor vocabulary, without invoking
// native getters, setters, migrations, or arbitrary custom value codecs.
// Formats opt in if their generic reader can delimit sequence items as well
// as named fields. Truly opaque fields are never guessed to be references.
using ReferenceConstraint = std::function<void(std::string_view, const CClassInfo&)>;
inline void scan_reference_value(std::istream&, const CType&, const CFormat&, const CContext&,
                                 const ReferenceConstraint&);
inline void scan_reference_fields(std::istream& in, const CClassInfo& cls, const CFormat& f,
                                  const CContext& c, const ReferenceConstraint& visit) {
    auto schema = fields(cls, c);
    auto opaque_context = c;
    opaque_context.limits().m_maxString = c.limits().m_maxGraphBytes;
    f.m_pBeginRead(in);
    std::size_t n = 0;
    while (auto key = f.m_pNextField(in, c)) {
        if (n++ >= c.limits().m_maxCollection)
            throw CLegacyException("object field limit exceeded");
        auto value = f.m_pReadGeneric(in, opaque_context);
        f.m_pFieldEndRead(in);
        auto field = std::find_if(schema.begin(), schema.end(),
                                  [&](const auto& item) { return item.m_name == *key; });
        if (field == schema.end()) {
            if (*key == DYNAMIC_SECTION_NAME && dynamic_property_schema())
                scan_dynamic_references(
                    value, f, c, [&](std::istream& body, const CType& type, const CContext& item) {
                        scan_reference_value(body, type, f, item, visit);
                    });
            continue;
        }
        auto& type = field->type();
        std::istringstream body(value.render());
        auto scoped = field_context(f, c, cls, *field);
        scan_reference_value(body, type, f, scoped ? *scoped : c, visit);
    }
    f.m_pEndRead(in);
}
inline void scan_reference_value(std::istream& in, const CType& type, const CFormat& f,
                                 const CContext& c, const ReferenceConstraint& visit) {
    if (type.kind() == TypeKind::POINTER && type.classAccessor()) {
        auto id = graph_identity_read(in, f, c);
        if (!id.empty())
            visit(id, *type.referencedClass());
    } else if (type.kind() == TypeKind::OBJECT && type.classAccessor()) {
        if (f.m_pInlineGraph) {
            if (!f.m_pTreeClassRead ||
                graph_class(f.m_pTreeClassRead(in, c), f, c) != type.referencedClass())
                throw CLegacyException("incompatible embedded graph class");
        }
        scan_reference_fields(in, *type.referencedClass(), f, c.nested(), visit);
    } else {
        scan_collection_children(
            in, type, f, c, [&](std::istream& body, const CType& child, const CContext& scope) {
                scan_reference_value(body, child, f, scope, visit);
            });
    }
}
inline memory::Vector<const CClassInfo*>
infer_unknown_bases(const memory::Vector<std::string>& names,
                    const memory::Vector<std::string>& bodies, const CObjectGraph& graph,
                    const memory::Vector<bool>& known, const CFormat& f, const CContext& c,
                    const GraphIndices& indices) {
    auto n = names.size();
    memory::Vector<const CClassInfo*> bases(n), scanned(n);
    struct CPopulation {
        memory::Vector<std::size_t> m_members;
        const CClassInfo* m_pBase = nullptr;
        bool m_bHinted = false;
    };
    memory::UnorderedMap<std::string_view, std::size_t> groups;
    memory::Vector<CPopulation> populations;
    memory::Vector<std::size_t> group_for(n);
    memory::Vector<std::size_t> work;
    for (std::size_t i = 0; i < n; ++i) {
        if (known[i]) {
            bases[i] = &graph.at(i).GetClassInfo();
            work.push_back(i);
            continue;
        }
        auto [it, inserted] = groups.emplace(names[i], populations.size());
        if (inserted) {
            CPopulation group;
            group.m_pBase =
                c.policy().m_unknownBaseFor ? c.policy().m_unknownBaseFor(names[i]) : nullptr;
            group.m_bHinted = bool(group.m_pBase);
            populations.push_back(std::move(group));
        }
        group_for[i] = it->second;
        populations[it->second].m_members.push_back(i);
    }
    auto narrow = [&](CPopulation& group, const CClassInfo& expected, std::string_view name) {
        if (!narrow_unknown_base(group.m_pBase, group.m_bHinted, expected,
                                 "incompatible unknown class base constraints: ", name))
            return;
        for (auto i : group.m_members) {
            bases[i] = &expected;
            work.push_back(i);
        }
    };
    // Seed every member of explicitly hinted classes, not just the first
    // identity whose incoming references happen to be visited.
    for (auto& group : populations)
        if (group.m_pBase)
            for (auto i : group.m_members) {
                bases[i] = group.m_pBase;
                work.push_back(i);
            }
    if (!known[0] && c.policy().m_unknownRootBase.get())
        narrow(populations[group_for[0]], *c.policy().m_unknownRootBase.get(), names[0]);
    auto constrain = [&](std::string_view id, const CClassInfo& expected) {
        auto i = graph_index(id, indices);
        if (known[i]) {
            if (!bases[i]->isA(expected))
                throw CLegacyException("incompatible known object base constraint: " + names[i]);
            return;
        }
        narrow(populations[group_for[i]], expected, names[i]);
    };
    // Narrowing follows the finite single-inheritance hierarchy. All instances
    // of the same unresolved serialized class are revisited when a newly
    // discovered base adds a more specific schema.
    while (!work.empty()) {
        auto i = work.back();
        work.pop_back();
        if (scanned[i] == bases[i])
            continue;
        scanned[i] = bases[i];
        std::istringstream in(bodies[i]);
        scan_reference_fields(in, *bases[i], f, c, constrain);
    }
    return bases;
}
} // namespace lo6rs::serialization::detail
