/** @file
 * @brief Shared native scalar dispatch, including configured physical overrides.
 */
#pragma once
#include <lo6rs/formats/binary.hpp>
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/formats/text_write.hpp>

namespace lo6rs::serialization {
struct CText;
struct CLegacyText;
/// Native value codec customization point. A value codec must not perform
/// independent object-graph discovery.
template <class T, class F> struct CCodec;
template <class F>
inline constexpr bool stream_value_format =
    std::same_as<F, CText> || std::same_as<F, CBinary> || std::same_as<F, CWire>;
template <class F>
inline constexpr bool native_scalar_format = stream_value_format<F> || std::same_as<F, CLegacyText>;

/// Native scalar codec; an absent optional physical override selects the native
/// representation, but a failed override never triggers a second attempt.
template <detail::NativeBinaryScalar T, class F>
    requires native_scalar_format<F>
struct CCodec<T, F> {
    using WriteResult = CResult<std::monostate>;
    static WriteResult writeImpl(std::ostream& s, const T& v, const CContext& c,
                                 CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native scalar write", {}, std::string(c.field().m_name)});
        if constexpr (stream_value_format<F>) {
            const auto* values_ptr = detail::context_execution(c).m_pStreamValues;
            if (values_ptr) {
                if constexpr (std::same_as<T, bool>) {
                    const auto result = values_ptr->writeBooleanImpl(s, v, context);
                    if (result.encounteredError())
                        return WriteResult::propagateFailure(result);
                    if (result.value())
                        return std::monostate{};
                } else if constexpr (std::integral<T>) {
                    return values_ptr->writeIntegerImpl(
                        s, static_cast<std::make_unsigned_t<T>>(v),
                        {sizeof(T), std::is_signed_v<T> ? StreamSignedness::SIGNED_VALUE
                                                        : StreamSignedness::UNSIGNED_VALUE},
                        context);
                } else {
                    using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
                    const auto result = values_ptr->writeFloatingBitsImpl(s, std::bit_cast<U>(v),
                                                                          sizeof(T), context);
                    if (result.encounteredError())
                        return WriteResult::propagateFailure(result);
                    if (result.value())
                        return std::monostate{};
                }
            }
        }
        if constexpr (std::same_as<F, CBinary>) {
            const auto* document_ptr = detail::context_execution(c).m_pBinaryDocument;
            if (document_ptr &&
                document_ptr->integerEncoding() == BinaryIntegerEncoding::ZIGZAG_VARUINT)
                return CWire::scalarWriteImpl(s, v, context);
            return CBinary::scalarWriteImpl(s, v, context);
        } else if constexpr (std::same_as<F, CWire>)
            return CWire::scalarWriteImpl(s, v, context);
        else if constexpr (std::same_as<T, bool>)
            return detail::write_text_boolean_impl(s, v, context);
        else
            return detail::number_write_impl(s, v, context);
    }
    static CResult<T> readImpl(std::istream& s, const CContext& c,
                               CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(
            context, {"native scalar read", {}, std::string(c.field().m_name)});
        if constexpr (stream_value_format<F>) {
            const auto* values_ptr = detail::context_execution(c).m_pStreamValues;
            if (values_ptr) {
                if constexpr (std::same_as<T, bool>) {
                    const auto result = values_ptr->readBooleanImpl(s, context);
                    if (result.encounteredError())
                        return CResult<T>::propagateFailure(result);
                    if (result.value().has_value())
                        return *result.value();
                } else if constexpr (std::integral<T>) {
                    using U = std::make_unsigned_t<T>;
                    const auto result = values_ptr->readIntegerImpl(
                        s,
                        {sizeof(T), std::is_signed_v<T> ? StreamSignedness::SIGNED_VALUE
                                                        : StreamSignedness::UNSIGNED_VALUE},
                        context);
                    if (result.encounteredError())
                        return CResult<T>::propagateFailure(result);
                    if (result.value() > std::numeric_limits<U>::max())
                        LO6RS_FAIL(context, CError("stream integer width exceeded"));
                    return std::bit_cast<T>(static_cast<U>(result.value()));
                } else {
                    using U = std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>;
                    const auto result = values_ptr->readFloatingBitsImpl(s, sizeof(T), context);
                    if (result.encounteredError())
                        return CResult<T>::propagateFailure(result);
                    if (result.value().has_value()) {
                        if (*result.value() > std::numeric_limits<U>::max())
                            LO6RS_FAIL(context, CError("stream floating bit width exceeded"));
                        return std::bit_cast<T>(static_cast<U>(*result.value()));
                    }
                }
            }
        }
        if constexpr (std::same_as<T, bool> && (std::same_as<F, CBinary> || std::same_as<F, CWire>))
            return detail::read_binary_boolean_impl(s, c.policy().m_resolveInvalidBinaryBoolean,
                                                    c.field().m_name, context);
        else if constexpr (std::same_as<F, CBinary>) {
            const auto* document_ptr = detail::context_execution(c).m_pBinaryDocument;
            if (document_ptr &&
                document_ptr->integerEncoding() == BinaryIntegerEncoding::ZIGZAG_VARUINT)
                return CWire::scalarReadImpl<T>(s, context);
            return CBinary::scalarReadImpl<T>(s, context);
        } else if constexpr (std::same_as<F, CWire>)
            return CWire::scalarReadImpl<T>(s, context);
        else if constexpr (std::same_as<T, bool>)
            return detail::read_text_boolean_impl(s, context);
        else
            return detail::read_text_number_impl<T>(s, context);
    }
    [[nodiscard]] static WriteResult tryWrite(std::ostream& s, const T& v, const CContext& c) {
        CCallStackDebugContext context;
        return writeImpl(s, v, c, context);
    }
    [[nodiscard]] static CResult<T> tryRead(std::istream& s, const CContext& c) {
        CCallStackDebugContext context;
        return readImpl(s, c, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Legacy reflection contract. Remove once all callers use result dispatch.
    /// @exceptionsonly
    static void write(std::ostream& s, const T& v, const CContext& c) {
        detail::legacy_result_value(tryWrite(s, v, c));
    }
    /// @exceptionsonly
    static T read(std::istream& s, const CContext& c) {
        return detail::legacy_result_value(tryRead(s, c));
    }
#endif
};
} // namespace lo6rs::serialization
