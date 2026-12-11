/** @file
 * @brief Class-name-discriminated binary inline object values.
 */
#pragma once
#include <lo6rs/serialization/record_layout.hpp>

namespace lo6rs::serialization {
/// An explicitly approved physical class name and exact reflected body.
struct CBinaryObjectAlternative {
    std::string m_name;
    std::shared_ptr<const CReflectedRecordLayout> m_pLayout;
};

namespace detail {
template <class Pointer, class Prepare>
CStreamRecordValue<Pointer>
record_binary_object_value(std::shared_ptr<const CStreamStringCodec> name_ptr,
                           const CClassInfo& base,
                           std::vector<CBinaryObjectAlternative> alternatives,
                           bool nullable, Prepare prepare) {
    auto name_codec = record_string(std::move(name_ptr));
    if (alternatives.empty())
        throw CError("missing binary object alternatives");
    struct CAlternative {
        std::string m_name;
        std::shared_ptr<const CReflectedRecordLayout> m_pLayout;
        CStreamRecordValue<Pointer> m_body;
    };
    std::vector<CAlternative> prepared;
    prepared.reserve(alternatives.size());
    for (auto& entry : alternatives) {
        if (entry.m_name.empty() || !entry.m_pLayout)
            throw CError("missing binary object name or layout");
        const auto& cls = entry.m_pLayout->targetClass();
        if (!cls.isA(base) || !cls.constructible() || entry.m_pLayout->textFramed())
            throw CError("incompatible binary object class or body");
        if (std::any_of(prepared.begin(), prepared.end(), [&](const auto& prior) {
                return prior.m_name == entry.m_name || &prior.m_pLayout->targetClass() == &cls;
            }))
            throw CError("duplicate binary object name or class");
        auto layout_ptr = entry.m_pLayout->prepare();
        auto body = prepare(*layout_ptr);
        prepared.push_back({std::move(entry.m_name), std::move(layout_ptr), std::move(body)});
    }
    const std::shared_ptr<const std::vector<CAlternative>> entries_ptr =
        memory::make_shared<std::vector<CAlternative>>(std::move(prepared));
    return {[name_codec, entries_ptr, nullable](auto& in, Pointer& value,
                                                const CContext& c) {
                if (c.knowledge().m_pAssetContext && !c.hasActiveAssetRead())
                    throw CError("binary object requires an enclosing asset read transaction");
                std::string name;
                auto options = c;
                options.limits().m_maxString = std::min(c.limits().m_maxString, in.remaining());
                name_codec.read(in, name, options);
                if (name.empty()) {
                    if (!nullable)
                        throw CError("unexpected null binary object");
                    value.reset();
                    return;
                }
                const auto it =
                    std::find_if(entries_ptr->begin(), entries_ptr->end(),
                                 [&](const auto& entry) { return entry.m_name == name; });
                if (it == entries_ptr->end())
                    throw CError("unapproved binary object name");
                it->m_body.read(in, value, c);
            },
            [name_codec, entries_ptr, nullable](auto& out, const Pointer& value,
                                               const CContext& c) {
                if (!value) {
                    if (!nullable)
                        throw CError("unexpected null binary object");
                    name_codec.write(out, std::string{}, c);
                    return;
                }
                const auto it = std::find_if(entries_ptr->begin(), entries_ptr->end(),
                                             [&](const auto& entry) {
                                                 return &entry.m_pLayout->targetClass() ==
                                                        &value->classInfo();
                                             });
                if (it == entries_ptr->end())
                    throw CError("unapproved binary object class");
                it->m_pLayout->requireEffectiveDefinition(c);
                name_codec.write(out, it->m_name, c);
                it->m_body.write(out, value, c);
            }};
}
} // namespace detail

/** Compose a configured string discriminator with a consecutive unique object
 * body. An empty name represents null only when nullable is selected. Each
 * name and concrete class must be unique. Names are application-chosen aliases;
 * no global class lookup, unknown-body skipping, or graph identity is implied.
 * The selected definition is checked before factory construction. The enclosing
 * native record owns publication and must propagate failures through any active
 * asset read transaction. Each nonnull body consumes one depth level. Global
 * object-count and allocation accounting across separate fields is not supplied.
 * The string codec and body must have unambiguous consecutive boundaries.
 */
inline CStreamRecordValue<std::unique_ptr<CObject>>
record_binary_object(std::shared_ptr<const CStreamStringCodec> name_ptr, const CClassInfo& base,
                     std::vector<CBinaryObjectAlternative> alternatives, bool nullable = false) {
    return detail::record_binary_object_value<std::unique_ptr<CObject>>(
        std::move(name_ptr), base, std::move(alternatives), nullable,
        [](const auto& layout) { return layout.asUniqueValue(); });
}

/// Class-name selector for privately constructed shared ownership. Uses the
/// same approved aliases, limits and exact class selection as the unique form.
/// Tree identity checks are supplied by the selected reflected body.
template <class T> requires std::derived_from<T, CObject>
CStreamRecordValue<std::shared_ptr<T>>
record_binary_shared_object(std::shared_ptr<const CStreamStringCodec> name_ptr,
                            std::vector<CBinaryObjectAlternative> alternatives,
                            bool nullable = false) {
    return detail::record_binary_object_value<std::shared_ptr<T>>(
        std::move(name_ptr), T::staticClassInfo(), std::move(alternatives), nullable,
        [](const auto& layout) { return layout.template asSharedValue<T>(); });
}
} // namespace lo6rs::serialization
