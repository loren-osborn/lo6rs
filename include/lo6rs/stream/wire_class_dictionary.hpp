/** @file
 * @brief Wire negotiation of ordered class layouts, independent of native factories.
 */
#pragma once
#include <lo6rs/binary/class_dictionary_storage.hpp>
#include <lo6rs/stream/wire_dictionary.hpp>

namespace lo6rs::serialization {
namespace wire_detail {
struct CClassCanonical {
    static void text(std::string_view value, const CContext& limits) {
        if (value.size() > limits.limits().m_maxString)
            throw CLegacyException("Wire class metadata string limit exceeded");
    }
    static void type(const CBinaryTypeLayout& value, const CContext& limits, std::size_t depth) {
        if (!depth || value.m_settings.size() > limits.limits().m_maxCollection ||
            value.m_children.size() > limits.limits().m_maxCollection)
            throw CLegacyException("Wire class type layout limit exceeded");
        text(value.m_tag, limits);
        for (const auto& setting : value.m_settings)
            text(setting, limits);
        for (const auto& child : value.m_children)
            type(child, limits, depth - 1);
    }
    std::string operator()(const memory::Vector<CBinaryClassLayout>& entries,
                           const CContext& limits) const {
        if (entries.size() > limits.limits().m_maxCollection)
            throw CLegacyException("Wire class dictionary count limit exceeded");
        auto bytes = canonical_class_dictionary(
            entries, {limits.limits().m_maxGraphBytes, limits.limits().m_maxDepth});
        memory::Vector<std::size_t> flattened;
        for (const auto& entry : entries) {
            text(entry.m_name, limits);
            const auto inherited = entry.m_parent ? flattened[*entry.m_parent] : 0;
            if (entry.m_properties.size() > limits.limits().m_maxCollection - inherited)
                throw CLegacyException("Wire class property count limit exceeded");
            flattened.push_back(inherited + entry.m_properties.size());
            for (const auto& property : entry.m_properties) {
                text(property.m_name, limits);
                type(property.m_type, limits, limits.limits().m_maxDepth);
            }
        }
        return bytes;
    }
};
} // namespace wire_detail
/** Agreed class-dictionary scope, digest, storage codec and resource ceilings.
 * The canonical evidence excludes physical encoding and native implementations.
 */
class CWireClassDictionaryContract
    : public wire_detail::CDictionaryContract<CBinaryClassLayout, CStoredClassDictionaryCodec,
                                              wire_detail::CClassCanonical> {
    using Base = wire_detail::CDictionaryContract<CBinaryClassLayout, CStoredClassDictionaryCodec,
                                                  wire_detail::CClassCanonical>;

public:
    using Base::Base;
};
/// Immutable ordered class layouts supplied by the authority after agreement.
class CWireClassDictionaryAuthority
    : public wire_detail::CDictionaryAuthority<CWireClassDictionaryContract> {
public:
    using wire_detail::CDictionaryAuthority<CWireClassDictionaryContract>::CDictionaryAuthority;
};
/// Receiver-side class layout candidate or verified synchronized snapshot.
class CWireClassDictionaryReceiver
    : public wire_detail::CDictionaryReceiver<CWireClassDictionaryContract> {
public:
    using wire_detail::CDictionaryReceiver<CWireClassDictionaryContract>::CDictionaryReceiver;
};
/// Bridge ready authoritative class layouts to the existing external class provider.
inline CExternalClassDictionaryProvider negotiated_class_dictionary_provider(
    std::shared_ptr<const CWireClassDictionaryAuthority> endpoint_ptr) {
    return wire_detail::provider<CBinaryClassLayout>(std::move(endpoint_ptr));
}
/// Bridge ready received layouts; no native class registration occurs here.
inline CExternalClassDictionaryProvider negotiated_class_dictionary_provider(
    std::shared_ptr<const CWireClassDictionaryReceiver> endpoint_ptr) {
    return wire_detail::provider<CBinaryClassLayout>(std::move(endpoint_ptr));
}
} // namespace lo6rs::serialization
