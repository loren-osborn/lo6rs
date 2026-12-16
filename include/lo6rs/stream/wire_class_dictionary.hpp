/** @file
 * @brief Wire negotiation of ordered class layouts, independent of native factories.
 */
#pragma once
#include <lo6rs/binary/class_dictionary_storage.hpp>
#include <lo6rs/stream/wire_dictionary.hpp>

namespace lo6rs::serialization {
namespace wire_detail {
struct CClassCanonical {
    using Status = CResult<std::monostate>;
    static Status text(std::string_view value, const CContext& limits,
                       CCallStackDebugContext& ctx) {
        if (value.size() > limits.limits().m_maxString)
            LO6RS_FAIL(ctx, CError(ErrorCode::STRING_LIMIT_EXCEEDED,
                                   "Wire class metadata string limit exceeded"));
        return std::monostate{};
    }
    static Status type(const CBinaryTypeLayout& value, const CContext& limits, std::size_t depth,
                       CCallStackDebugContext& ctx) {
        if (!depth || value.m_settings.size() > limits.limits().m_maxCollection ||
            value.m_children.size() > limits.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("Wire class type layout limit exceeded"));
        if (const auto valid = text(value.m_tag, limits, ctx); valid.encounteredError())
            return valid;
        for (const auto& setting : value.m_settings)
            if (const auto valid = text(setting, limits, ctx); valid.encounteredError())
                return valid;
        for (const auto& child : value.m_children)
            if (const auto valid = type(child, limits, depth - 1, ctx); valid.encounteredError())
                return valid;
        return std::monostate{};
    }
    CResult<std::string> operator()(const memory::Vector<CBinaryClassLayout>& entries,
                                    const CContext& limits, CCallStackDebugContext& ctx) const {
        using Result = CResult<std::string>;
        if (entries.size() > limits.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("Wire class dictionary count limit exceeded"));
        auto bytes = canonical_class_dictionary_impl(
            entries, {limits.limits().m_maxGraphBytes, limits.limits().m_maxDepth}, ctx);
        if (bytes.encounteredError())
            return bytes;
        memory::Vector<std::size_t> flattened;
        for (const auto& entry : entries) {
            if (const auto valid = text(entry.m_name, limits, ctx); valid.encounteredError())
                return Result::propagateFailure(valid);
            const auto inherited = entry.m_parent ? flattened[*entry.m_parent] : 0;
            if (entry.m_properties.size() > limits.limits().m_maxCollection - inherited)
                LO6RS_FAIL(ctx, CError("Wire class property count limit exceeded"));
            flattened.push_back(inherited + entry.m_properties.size());
            for (const auto& property : entry.m_properties) {
                if (const auto valid = text(property.m_name, limits, ctx); valid.encounteredError())
                    return Result::propagateFailure(valid);
                if (const auto valid =
                        type(property.m_type, limits, limits.limits().m_maxDepth, ctx);
                    valid.encounteredError())
                    return Result::propagateFailure(valid);
            }
        }
        return bytes;
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary caller in the reconciliation-dictionary decoder.
    /// @exceptionsonly
    std::string operator()(const memory::Vector<CBinaryClassLayout>& entries,
                           const CContext& limits) const {
        CCallStackDebugContext ctx;
        return detail::legacy_result_value((*this)(entries, limits, ctx));
    }
#endif
};
} // namespace wire_detail
/** Agreed class-dictionary scope, digest, storage codec and resource ceilings.
 * The canonical evidence excludes physical encoding and native implementations.
 */
class CWireClassDictionaryContract
    : public wire_detail::CDictionaryContract<CWireClassDictionaryContract, CBinaryClassLayout,
                                              CStoredClassDictionaryCodec,
                                              wire_detail::CClassCanonical> {
    using Base =
        wire_detail::CDictionaryContract<CWireClassDictionaryContract, CBinaryClassLayout,
                                         CStoredClassDictionaryCodec, wire_detail::CClassCanonical>;

public:
    using Base::Base;
};
/// Immutable ordered class layouts supplied by the authority after agreement.
class CWireClassDictionaryAuthority
    : public wire_detail::CDictionaryAuthority<CWireClassDictionaryAuthority,
                                               CWireClassDictionaryContract> {
public:
    using wire_detail::CDictionaryAuthority<CWireClassDictionaryAuthority,
                                            CWireClassDictionaryContract>::CDictionaryAuthority;
};
/// Receiver-side class layout candidate or verified synchronized snapshot.
class CWireClassDictionaryReceiver
    : public wire_detail::CDictionaryReceiver<CWireClassDictionaryReceiver,
                                              CWireClassDictionaryContract> {
public:
    using wire_detail::CDictionaryReceiver<CWireClassDictionaryReceiver,
                                           CWireClassDictionaryContract>::CDictionaryReceiver;
};
/// Bridge ready authoritative class layouts to the existing external class provider.
template <class Endpoint>
    requires(std::same_as<Endpoint, CWireClassDictionaryAuthority> ||
             std::same_as<Endpoint, CWireClassDictionaryReceiver>)
CResult<CExternalClassDictionaryProvider>
negotiated_class_dictionary_provider_impl(std::shared_ptr<const Endpoint> endpoint_ptr,
                                          CCallStackDebugContext& ctx) {
    return wire_detail::provider_impl<CBinaryClassLayout>(std::move(endpoint_ptr), ctx);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline CExternalClassDictionaryProvider negotiated_class_dictionary_provider(
    std::shared_ptr<const CWireClassDictionaryAuthority> endpoint_ptr) {
    return wire_detail::provider<CBinaryClassLayout>(std::move(endpoint_ptr));
}
/// Bridge ready received layouts; no native class registration occurs here.
/// @exceptionsonly
inline CExternalClassDictionaryProvider negotiated_class_dictionary_provider(
    std::shared_ptr<const CWireClassDictionaryReceiver> endpoint_ptr) {
    return wire_detail::provider<CBinaryClassLayout>(std::move(endpoint_ptr));
}
#endif
} // namespace lo6rs::serialization
