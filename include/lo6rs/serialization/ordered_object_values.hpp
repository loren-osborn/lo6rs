/** @file
 * @brief Application-approved polymorphic ordered line object values.
 */
#pragma once
#include <lo6rs/serialization/record_layout.hpp>
#include <lo6rs/stream/ordered_line_values.hpp>

namespace lo6rs::serialization {
/// Bind a physical tag to an explicitly approved reflected record builder.
/// The builder is snapshotted when the value codec is constructed.
struct COrderedObjectAlternative {
    std::string m_tag;
    std::shared_ptr<const CReflectedRecordLayout> m_pLayout;
};

/** A bounded polymorphic child with unique ownership and optional explicit null.
 * Each tag and exact native class must appear at most once. The chosen class
 * must derive from base, be constructible and match the effective definition
 * before its registered factory is invoked. Unknown tags and incompatible
 * profiles reject; no implicit class lookup or recovery is performed.
 *
 * Asset-context reads require an enclosing asset transaction (for example,
 * read_asset_document), so a later sibling failure can roll back knowledge.
 * The caller must propagate failures. The base descriptor must outlive this
 * codec, as with other reflected record layouts. This is a value definition,
 * not a graph reference or a parameterized factory representation.
 */
inline CStreamRecordValue<std::unique_ptr<CObject>>
record_ordered_object(COrderedLineGrammar grammar, std::string name, const CClassInfo& base,
                      std::vector<COrderedObjectAlternative> alternatives, bool nullable = false) {
    grammar.validateFieldName(name);
    if (alternatives.empty() || (nullable && !grammar.hasNullToken()))
        throw CLegacyException("invalid ordered object alternatives or null policy");
    for (std::size_t i = 0; i < alternatives.size(); ++i) {
        auto& entry = alternatives[i];
        if (entry.m_tag.empty() || !entry.m_pLayout)
            throw CLegacyException("missing ordered object tag or layout");
        (void)grammar.encodeField(name, entry.m_tag, std::numeric_limits<std::size_t>::max());
        const auto& cls = entry.m_pLayout->targetClass();
        if (!cls.isA(base) || !cls.constructible())
            throw CLegacyException("incompatible ordered object class");
        for (std::size_t j = 0; j < i; ++j)
            if (alternatives[j].m_tag == entry.m_tag ||
                &alternatives[j].m_pLayout->targetClass() == &cls)
                throw CLegacyException("duplicate ordered object tag or class");
        entry.m_pLayout = entry.m_pLayout->prepare();
    }
    const std::shared_ptr<const std::vector<COrderedObjectAlternative>> alternatives_ptr =
        memory::make_shared<std::vector<COrderedObjectAlternative>>(std::move(alternatives));
    return {[grammar, name, alternatives_ptr, nullable](auto& in, std::unique_ptr<CObject>& value,
                                                        const CContext& c) {
                if (c.knowledge().m_pAssetContext && !c.hasActiveAssetRead())
                    throw CLegacyException(
                        "ordered object requires an enclosing asset read transaction");
                auto child = c.nested();
                const auto block = grammar.readBlock(in.m_stream, in.remaining(), c);
                const auto& header = block.records().front();
                if (header.name() != name)
                    throw CLegacyException("unexpected ordered object label");
                if (header.kind() == OrderedLineKind::NULL_FIELD) {
                    if (!nullable)
                        throw CLegacyException("unexpected null ordered object");
                    value.reset();
                    return;
                }
                const auto it =
                    std::find_if(alternatives_ptr->begin(), alternatives_ptr->end(),
                                 [&](const auto& entry) { return entry.m_tag == header.value(); });
                if (it == alternatives_ptr->end())
                    throw CLegacyException("unapproved ordered object tag");
                const auto& plan = *it->m_pLayout;
                plan.requireEffectiveDefinition(child);
                auto body = grammar.blockBody(block, c);
                child.limits().m_maxGraphBytes = body.size();
                std::istringstream input(std::move(body));
                auto object_ptr = plan.targetClass().create();
                plan.readObject(input, child.limits().m_maxGraphBytes, *object_ptr, child);
                value = std::move(object_ptr);
            },
            [grammar, name, alternatives_ptr,
             nullable](auto& out, const std::unique_ptr<CObject>& value, const CContext& c) {
                auto child = c.nested();
                if (!value) {
                    if (!nullable)
                        throw CLegacyException("unexpected null ordered object");
                    detail::literal(out.m_stream,
                                    grammar.encodeField(name, std::nullopt, out.remaining(), c));
                    return;
                }
                const auto it = std::find_if(
                    alternatives_ptr->begin(), alternatives_ptr->end(), [&](const auto& entry) {
                        return &entry.m_pLayout->targetClass() == &value->GetClassInfo();
                    });
                if (it == alternatives_ptr->end())
                    throw CLegacyException("unapproved ordered object class");
                child.limits().m_maxGraphBytes =
                    std::min(c.limits().m_maxGraphBytes, out.remaining());
                const auto body = it->m_pLayout->encodeObject(*value, child);
                detail::literal(out.m_stream,
                                grammar.encodeBlock(name, it->m_tag, body, out.remaining(), c));
            }};
}
} // namespace lo6rs::serialization
