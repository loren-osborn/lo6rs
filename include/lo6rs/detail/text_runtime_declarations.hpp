/** @file
 * @brief Operation-local lazy selection of portable Text runtime declarations.
 */
#pragma once
#include <lo6rs/schema_definitions.hpp>

namespace lo6rs::serialization::detail {
/** Index a bounded declaration section without installing it. Only a missing
 * named class and its declared local ancestors are considered for installation.
 * Unavailable type codecs, local ancestors or native bridges leave the class
 * unresolved for the host's ordinary reconstruction policy. Malformed selected
 * declarations and conflicts with authoritative definitions are errors.
 */
class CTextRuntimeDeclarations {
    const schema::CSchemaDocument& m_document;
    const schema::CSchemaRegistry& m_codecs;
    const CContext& m_context;
    std::span<const schema::CSchemaNativeBase> m_bases;
    std::map<std::string_view, std::size_t, std::less<>> m_programmatic, m_human;

public:
    CTextRuntimeDeclarations(const schema::CSchemaDocument& document,
                             const schema::CSchemaRegistry& codecs, const CContext& context,
                             std::span<const schema::CSchemaNativeBase> bases)
        : m_document(document), m_codecs(codecs), m_context(context), m_bases(bases) {
        if (document.m_classes.size() > context.limits().m_maxCollection)
            throw CLegacyException("schema class limit exceeded");
        std::size_t properties = 0, arguments = 0;
        for (std::size_t i = 0; i < document.m_classes.size(); ++i) {
            const auto& declaration = document.m_classes[i];
            if (!m_programmatic.emplace(declaration.m_programmatic, i).second ||
                !m_human.emplace(declaration.m_human, i).second)
                throw CLegacyException("ambiguous portable Text class declaration");
            if (declaration.m_properties.size() > context.limits().m_maxCollection - properties)
                throw CLegacyException("schema property limit exceeded");
            properties += declaration.m_properties.size();
            for (const auto& property : declaration.m_properties) {
                if (property.m_type.m_arguments.size() >
                    context.limits().m_maxCollection - arguments)
                    throw CLegacyException("schema argument limit exceeded");
                arguments += property.m_type.m_arguments.size();
            }
        }
    }

    void tryInstall(std::string_view name) const {
        if (!m_context.knowledge().m_pAssetContext ||
            m_context.knowledge().m_pAssetContext->frozen() ||
            m_context.compatibilityMode() == CompatibilityMode::STRICT)
            return;
        auto found = m_human.find(name);
        if (found == m_human.end())
            return;
        memory::Vector<std::size_t> ancestry;
        auto index = found->second;
        for (;;) {
            if (ancestry.size() >= m_context.limits().m_maxDepth)
                throw CLegacyException("schema inheritance depth limit exceeded");
            ancestry.push_back(index);
            const auto& declaration = m_document.m_classes[index];
            if (std::any_of(declaration.m_properties.begin(), declaration.m_properties.end(),
                            [&](const auto& property) {
                                return !m_codecs.hasCodec(property.m_type.m_kind);
                            }))
                return;
            if (!declaration.m_bParentLocal) {
                if (std::none_of(m_bases.begin(), m_bases.end(), [&](const auto& base) {
                        return base.m_pClass &&
                               std::string_view(base.m_pClass->name().m_programmatic) ==
                                   declaration.m_parent;
                    }))
                    return;
                break;
            }
            const auto parent = m_programmatic.find(declaration.m_parent);
            if (parent == m_programmatic.end())
                return;
            if (parent->second >= index)
                throw CLegacyException("schema parent must precede its child");
            index = parent->second;
        }
        schema::CSchemaDocument selected;
        for (auto it = ancestry.rbegin(); it != ancestry.rend(); ++it)
            selected.m_classes.push_back(m_document.m_classes[*it]);
        schema::detail::install_runtime_schema_impl(selected, m_context, m_codecs, m_bases, true);
    }
};
} // namespace lo6rs::serialization::detail
