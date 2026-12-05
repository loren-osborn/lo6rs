/** @file
 * @brief Capture and narrow class-wide constraints before tree construction.
 */
#pragma once
#include <lo6rs/tree/framing.hpp>
#include <lo6rs/tree/capture.hpp>
#include <lo6rs/detail/class_names.hpp>
#include <lo6rs/detail/unknown_class_policy.hpp>
#include <lo6rs/detail/recovery_scan.hpp>

namespace lo6rs::serialization::detail {
inline bool tree_discovery_supported(const CFormat& f, const CContext& c) {
    // This capability describes generic field/item delimitation. Contextual
    // headers/prefixes require their own discovery contract and are not guessed.
    return c.unknown_classes == UnknownClassPolicy::PRESERVE && f.generic_reference_scan &&
           recoverable_tree_class(f) && f.tree_class_read && !f.m_pTreeClassContextRead &&
           !f.m_pSequenceBeginContextRead && !f.m_pSequenceItemPrefixRead;
}
/// Captures a population without native factories, then resolves class-wide base constraints.
/// The Format and options must outlive this discovery pass.
class CTreeDiscovery {
    struct CField {
        std::string key;
        CGenericValue value;
        bool scanned = false;
    };
    struct CRecord : memory::CAllocated {
        std::string name;
        std::size_t m_depth;
        const CClassInfo* known;
        const CClassInfo* scanned = nullptr;
        memory::Vector<CField> fields;
        CRecord(std::string n, std::size_t d, const CClassInfo* pK)
            : name(std::move(n)), m_depth(d), known(pK) {}
    };
    struct CPopulation {
        const CClassInfo* base = nullptr;
        bool m_hinted = false;
        memory::Vector<std::size_t> members;
    };
    const CFormat& m_format;
    const CContext& m_context;
    memory::Vector<std::unique_ptr<CRecord>> m_records;
    memory::Vector<std::size_t> m_work;
    memory::UnorderedMap<std::string, CPopulation> m_groups;

    void narrow(CPopulation& group, const CClassInfo& expected, std::string_view name) {
        if (!narrow_unknown_base(group.base, group.m_hinted, expected,
                                 "incompatible unknown tree class base constraints: ", name))
            return;
        for (auto index : group.members)
            m_work.push_back(index);
    }
    void captureRecord(std::istream& in, std::string name, const CClassInfo& expected,
                        const CContext& c, bool root, bool embedded) {
        if (name.empty() || !c.m_maxDepth || m_records.size() >= c.m_maxCollection)
            throw CError("invalid tree class or object limit exceeded during discovery");
        auto pCls = graph_class(name, m_format, c);
        if (!pCls && c.m_loadGraphClass && !m_groups.contains(name)) {
            c.m_loadGraphClass(name, m_format);
            pCls = graph_class(name, m_format, c);
        }
        if (pCls) {
            if (m_groups.contains(name) || !pCls->isA(expected) || (embedded && pCls != &expected))
                throw CError("incompatible tree class during discovery: " + name);
        } else if (embedded) {
            throw CError("incompatible embedded tree class");
        }
        auto pRecord = std::make_unique<CRecord>(std::move(name), c.m_maxDepth, pCls);
        auto index = m_records.size();
        if (!pCls) {
            auto [it, fresh] = m_groups.try_emplace(pRecord->name);
            auto& group = it->second;
            if (fresh && c.m_unknownBaseFor) {
                group.base = c.m_unknownBaseFor(pRecord->name);
                group.m_hinted = bool(group.base);
            }
            narrow(group, expected, pRecord->name);
            if (root && c.m_pUnknownRootBase)
                narrow(group, *c.m_pUnknownRootBase, pRecord->name);
            group.members.push_back(index);
        }
        auto opaque = c;
        opaque.m_maxString = c.m_maxGraphBytes;
        m_format.begin_read(in);
        memory::UnorderedSet<std::string> keys;
        while (auto key = m_format.next_field(in, c)) {
            if (pRecord->fields.size() >= c.m_maxCollection || !keys.insert(*key).second)
                throw CError("duplicate tree field or field limit exceeded during discovery");
            pRecord->fields.push_back({std::move(*key), m_format.read_generic(in, opaque)});
            m_format.field_end_read(in);
        }
        m_format.end_read(in);
        if (in.bad() || in.fail())
            throw CError("invalid tree body during discovery");
        m_records.push_back(std::move(pRecord));
        m_work.push_back(index);
    }
    void scanValue(std::istream& in, const CType& type, const CContext& c) {
        if (type.classAccessor() &&
            (type.kind() == TypeKind::OBJECT || type.kind() == TypeKind::POINTER)) {
            auto name = m_format.tree_class_read(in, c);
            if (name.empty() && type.kind() == TypeKind::POINTER)
                return;
            captureRecord(in, std::move(name), *type.referencedClass(), c.nested(), false,
                           type.kind() == TypeKind::OBJECT);
        } else {
            scan_collection_children(in, type, m_format, c,
                                     [&](std::istream& body, const CType& child,
                                         const CContext& scope) { scanValue(body, child, scope); });
        }
    }

public:
    CTreeDiscovery(const CFormat& f, const CContext& c) : m_format(f), m_context(c) {}
    std::string captureRoot(std::istream& in, const CClassInfo& expected) {
        CTreeCaptureInput capture(in.rdbuf());
        std::istream stream(&capture);
        auto name = m_format.tree_class_read(stream, m_context);
        captureRecord(stream, std::move(name), expected, m_context, true, false);
        return capture.take();
    }
    void finish(TreeUnknownBases& bases) {
        // Narrowing only moves down a finite native inheritance hierarchy.
        // A newly exposed field is scanned once per occurrence; previous
        // constraints remain valid and no opaque field is guessed to be an object.
        for (std::size_t next = 0; next < m_work.size(); ++next) {
            auto& record = *m_records[m_work[next]];
            auto base = record.known ? record.known : m_groups.at(record.name).base;
            if (record.scanned == base)
                continue;
            record.scanned = base;
            auto c = m_context;
            c.m_maxDepth = record.m_depth;
            auto schema = fields(*base, c);
            for (auto& field : record.fields) {
                if (field.scanned)
                    continue;
                auto found = std::find_if(schema.begin(), schema.end(),
                                          [&](const auto& item) { return item.name == field.key; });
                if (found == schema.end()) {
                    if (field.key == dynamic_section_name && dynamic_property_schema()) {
                        field.scanned = true;
                        scan_dynamic_references(
                            field.value, m_format, c,
                            [&](std::istream& body, const CType& type, const CContext& item) {
                                scanValue(body, type, item);
                            });
                        field.value = {};
                    }
                    continue;
                }
                field.scanned = true;
                auto& type = found->type();
                std::istringstream body(field.value.render());
                scanValue(body, type, c);
                field.value = {};
            }
        }
        for (auto& [name, group] : m_groups)
            bases.emplace(name, group.base);
    }
};
} // namespace lo6rs::serialization::detail
