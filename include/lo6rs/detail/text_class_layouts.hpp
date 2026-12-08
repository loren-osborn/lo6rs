/** @file
 * @brief Selected Text class layout inventory and exact host shape comparison.
 */
#pragma once
#include <lo6rs/binary/class_dictionary_storage.hpp>
#include <lo6rs/binary/type_description.hpp>
#include <lo6rs/serialization/field_selection.hpp>

namespace lo6rs::serialization::detail {
/** Operation-local parent-first inventory of selected reflected class layouts.
 * Text class/field spellings identify entries; type descriptions reuse the
 * existing semantic shape vocabulary (including programmatic reference names).
 * This is layout evidence, not a native binding or full CType declaration.
 */
class CTextClassLayouts {
    memory::Vector<CBinaryClassLayout> m_entries;
    memory::Map<std::string, std::size_t, std::less<>> m_indices;
    const std::size_t m_maxDepth;

    static std::string name(const CClassInfo& cls, const CContext& c) {
        return std::string(graph_class_name(cls, c).m_human);
    }
    memory::Vector<CBinaryPropertyLayout> ownFields(const CClassInfo& cls, const CContext& c) const {
        const auto selected = fields(cls, c);
        const auto inherited = cls.parent() ? fields(*cls.parent(), c).size() : 0;
        if (selected.size() > c.m_maxCollection)
            throw CError("Text class property count exceeded");
        memory::Vector<CBinaryPropertyLayout> result;
        const CBinaryConfiguration descriptions;
        for (std::size_t i = inherited; i < selected.size(); ++i)
            result.push_back({std::string(selected[i].m_name),
                              binary_detail::describe(selected[i].type(), descriptions, c, m_maxDepth)});
        return result;
    }
    std::size_t visit(const CClassInfo& cls, const CContext& c, std::size_t depth,
                      bool capture_bool) {
        if (!depth)
            throw CError("Text class inheritance depth exceeded");
        const auto parent = cls.parent()
                                ? std::optional<std::size_t>(visit(*cls.parent(), c, depth - 1,
                                                                  capture_bool))
                                : std::nullopt;
        const auto class_name = name(cls, c);
        if (class_name.empty() || class_name.size() > c.m_maxString ||
            graph_class(class_name, format<CText>(), c) != &cls)
            throw CError("invalid or ambiguous Text class layout identity");
        auto properties = ownFields(cls, c);
        if (auto prior = m_indices.find(class_name); prior != m_indices.end()) {
            const auto& entry = m_entries[prior->second];
            if (entry.m_parent != parent || entry.m_properties != properties)
                throw CError("Text class layout mismatch: " + class_name);
            return prior->second;
        }
        if (!capture_bool)
            throw CError("missing Text class layout: " + class_name);
        if (m_entries.size() >= c.m_maxCollection)
            throw CError("Text class layout count exceeded");
        const auto index = m_entries.size();
        m_entries.push_back({class_name, parent, std::move(properties)});
        m_indices.emplace(class_name, index);
        return index;
    }

public:
    explicit CTextClassLayouts(const CContext& c) : m_maxDepth(c.m_maxDepth) {}
    CTextClassLayouts(memory::Vector<CBinaryClassLayout> entries, const CContext& c)
        : m_entries(std::move(entries)), m_maxDepth(c.m_maxDepth) {
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            m_indices.emplace(m_entries[i].m_name, i);
    }
    const auto& entries() const noexcept { return m_entries; }
    void capture(const CObject& object, const CContext& c) {
        if (object.genericData() && object.genericData()->m_unknownClassName)
            throw CError("unresolved class has no verified Text layout");
        (void)visit(object.classInfo(), c, m_maxDepth, true);
    }
    void verify(const CClassInfo& cls, const CContext& c) {
        (void)visit(cls, c, m_maxDepth, false);
    }
    void verifyAll(const CContext& c) {
        for (const auto& entry : m_entries) {
            const auto* cls_ptr = graph_class(entry.m_name, format<CText>(), c);
            if (!cls_ptr)
                throw CError("unavailable Text class layout: " + entry.m_name);
            verify(*cls_ptr, c);
        }
    }
};
} // namespace lo6rs::serialization::detail
