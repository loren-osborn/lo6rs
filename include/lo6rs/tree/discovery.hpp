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
    return c.unknownClasses() == UnknownClassPolicy::PRESERVE && f.m_bGenericReferenceScan &&
           recoverable_tree_class(f) && f.m_pTreeClassRead && !f.m_pTreeClassContextRead &&
           !f.m_pSequenceBeginContextRead && !f.m_pSequenceItemPrefixRead;
}
/// Captures a population without native factories, then resolves class-wide base constraints.
/// The Format and options must outlive this discovery pass.
class CTreeDiscovery {
    struct CField {
        std::string m_key;
        CGenericValue m_value;
        bool m_bScanned = false;
    };
    struct CRecord : memory::CAllocated {
        std::string m_name;
        std::size_t m_depth;
        const CClassInfo* m_pKnown;
        const CClassInfo* m_pScanned = nullptr;
        memory::Vector<CField> m_fields;
        CRecord(std::string n, std::size_t d, const CClassInfo* k_ptr)
            : m_name(std::move(n)), m_depth(d), m_pKnown(k_ptr) {}
    };
    struct CPopulation {
        const CClassInfo* m_pBase = nullptr;
        bool m_bHinted = false;
        memory::Vector<std::size_t> m_members;
    };
    const CFormat& m_format;
    const CContext& m_context;
    memory::Vector<std::unique_ptr<CRecord>> m_records;
    memory::Vector<std::size_t> m_work;
    memory::UnorderedMap<std::string, CPopulation> m_groups;

    void narrow(CPopulation& group, const CClassInfo& expected, std::string_view name) {
        if (!narrow_unknown_base(group.m_pBase, group.m_bHinted, expected,
                                 "incompatible unknown tree class base constraints: ", name))
            return;
        for (auto index : group.m_members)
            m_work.push_back(index);
    }
    void captureRecord(std::istream& in, std::string name, const CClassInfo& expected,
                       const CContext& c, bool root_bool, bool embedded_bool) {
        if (name.empty() || !c.limits().m_maxDepth ||
            m_records.size() >= c.limits().m_maxCollection)
            throw CLegacyException("invalid tree class or object limit exceeded during discovery");
        auto cls_ptr = graph_class(name, m_format, c);
        if (!cls_ptr && c.policy().m_loadGraphClass && !m_groups.contains(name)) {
            c.policy().m_loadGraphClass(name, m_format);
            cls_ptr = graph_class(name, m_format, c);
        }
        if (cls_ptr) {
            if (m_groups.contains(name) || !cls_ptr->isA(expected) ||
                (embedded_bool && cls_ptr != &expected))
                throw CLegacyException("incompatible tree class during discovery: " + name);
        } else if (embedded_bool) {
            throw CLegacyException("incompatible embedded tree class");
        }
        auto record_ptr =
            std::make_unique<CRecord>(std::move(name), c.limits().m_maxDepth, cls_ptr);
        auto index = m_records.size();
        if (!cls_ptr) {
            auto [it, fresh] = m_groups.try_emplace(record_ptr->m_name);
            auto& group = it->second;
            if (fresh && c.policy().m_unknownBaseFor) {
                group.m_pBase = c.policy().m_unknownBaseFor(record_ptr->m_name);
                group.m_bHinted = bool(group.m_pBase);
            }
            narrow(group, expected, record_ptr->m_name);
            if (root_bool && c.policy().m_unknownRootBase.get())
                narrow(group, *c.policy().m_unknownRootBase.get(), record_ptr->m_name);
            group.m_members.push_back(index);
        }
        auto opaque = c;
        opaque.limits().m_maxString = c.limits().m_maxGraphBytes;
        m_format.m_pBeginRead(in);
        memory::UnorderedSet<std::string> keys;
        while (auto key = m_format.m_pNextField(in, c)) {
            if (record_ptr->m_fields.size() >= c.limits().m_maxCollection ||
                !keys.insert(*key).second)
                throw CLegacyException(
                    "duplicate tree field or field limit exceeded during discovery");
            record_ptr->m_fields.push_back({std::move(*key), m_format.m_pReadGeneric(in, opaque)});
            m_format.m_pFieldEndRead(in);
        }
        m_format.m_pEndRead(in);
        if (in.bad() || in.fail())
            throw CLegacyException("invalid tree body during discovery");
        m_records.push_back(std::move(record_ptr));
        m_work.push_back(index);
    }
    void scanValue(std::istream& in, const CType& type, const CContext& c) {
        if (type.classAccessor() &&
            (type.kind() == TypeKind::OBJECT || type.kind() == TypeKind::POINTER)) {
            auto name = m_format.m_pTreeClassRead(in, c);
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
        auto name = m_format.m_pTreeClassRead(stream, m_context);
        captureRecord(stream, std::move(name), expected, m_context, true, false);
        return capture.take();
    }
    void finish(TreeUnknownBases& bases) {
        // Narrowing only moves down a finite native inheritance hierarchy.
        // A newly exposed field is scanned once per occurrence; previous
        // constraints remain valid and no opaque field is guessed to be an object.
        for (std::size_t next = 0; next < m_work.size(); ++next) {
            auto& record = *m_records[m_work[next]];
            auto base_ptr = record.m_pKnown ? record.m_pKnown : m_groups.at(record.m_name).m_pBase;
            if (record.m_pScanned == base_ptr)
                continue;
            record.m_pScanned = base_ptr;
            auto c = m_context;
            c.limits().m_maxDepth = record.m_depth;
            auto schema = fields(*base_ptr, c);
            for (auto& field : record.m_fields) {
                if (field.m_bScanned)
                    continue;
                auto found = std::find_if(schema.begin(), schema.end(), [&](const auto& item) {
                    return item.m_name == field.m_key;
                });
                if (found == schema.end()) {
                    if (field.m_key == DYNAMIC_SECTION_NAME && dynamic_property_schema()) {
                        field.m_bScanned = true;
                        scan_dynamic_references(
                            field.m_value, m_format, c,
                            [&](std::istream& body, const CType& type, const CContext& item) {
                                scanValue(body, type, item);
                            });
                        field.m_value = {};
                    }
                    continue;
                }
                field.m_bScanned = true;
                auto& type = found->type();
                std::istringstream body(field.m_value.render());
                scanValue(body, type, c);
                field.m_value = {};
            }
        }
        for (auto& [name, group] : m_groups)
            bases.emplace(name, group.m_pBase);
    }
};
} // namespace lo6rs::serialization::detail
