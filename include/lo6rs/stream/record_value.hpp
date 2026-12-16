/** @file
 * @brief Erased result-native byte-record operations and bounded staging views.
 */
#pragma once
#include <lo6rs/binary/layouts.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/failure_reporting.hpp>
#include <functional>
#include <istream>
#include <ostream>
#include <utility>

namespace lo6rs::serialization {
namespace stream_detail {
// All child values execute synchronously against the same bounded transport.
struct CRecordInput {
    std::istream& m_stream;
    const detail::CLimitedInput& m_bound;
    std::size_t remaining() const noexcept {
        return m_bound.remaining();
    }
};
struct CRecordOutput {
    std::ostream& m_stream;
    const std::size_t& m_remaining;
    std::size_t remaining() const noexcept {
        return m_remaining;
    }
};

using RecordStatus = CResult<std::monostate>;

// Temporary adapter for callbacks that still exclusively report failure via
// CLegacyException. Do not catch other application exceptions, and do not
// round-trip native result failures through this adapter. Preserve the legacy
// diagnostic as a cause rather than losing its original type or evidence.
template <class Operation>
auto record_callback_impl(CCallStackDebugContext& ctx, Operation&& operation)
    -> std::invoke_result_t<Operation> {
#if LO6RS_HAS_EXCEPTIONS
    try {
        return std::invoke(std::forward<Operation>(operation));
    } catch (const CLegacyException& error) {
        LO6RS_FAIL(ctx, CError(error.code(), error.what(), error.shareError()));
    }
#else
    (void)ctx;
    return std::invoke(std::forward<Operation>(operation));
#endif
}

#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class T> T legacy_record_value(CResult<T> result) {
    // Preserve the field path in what(), but never serialize the entire cause
    // chain into a new cause. Recursive legacy crossings would double it.
    if (result.encounteredError()) {
        std::string message;
        for (auto* frame_ptr = result.context(); frame_ptr; frame_ptr = frame_ptr->m_pInner.get())
            if (!frame_ptr->m_fieldName.empty())
                message += frame_ptr->m_fieldName + ": ";
        message += result.getError()->what();
        throw CLegacyException(result.getError()->code(), message, result.shareError());
    }
    return ::lo6rs::detail::take_fresh_success(std::move(result));
}
#endif
} // namespace stream_detail

/// A trusted executable value representation, independent of storage binding.
/// Callbacks borrow private staging storage and context only for the call.
/// Native readers/writers return a status; legacy callbacks are supported only
/// with compiler exceptions. An empty result callback reports a configuration
/// failure before it is invoked. Failed operations may consume/emit a prefix.
template <class T> class CStreamRecordValue {
public:
    using Value = T;
    using Status = stream_detail::RecordStatus;
    using Reader = std::function<Status(stream_detail::CRecordInput&, T&, const CContext&,
                                        CCallStackDebugContext&)>;
    using Writer = std::function<Status(stream_detail::CRecordOutput&, const T&, const CContext&,
                                        CCallStackDebugContext&)>;

private:
    Reader m_read;
    Writer m_write;
    std::optional<CBinaryTypeLayout> m_description;

public:
    template <class R, class W>
        requires std::constructible_from<Reader, R> && std::constructible_from<Writer, W>
    CStreamRecordValue(R read, W write, std::optional<CBinaryTypeLayout> description = {})
        : m_read(std::move(read)), m_write(std::move(write)),
          m_description(std::move(description)) {}
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    using LegacyReader = std::function<void(stream_detail::CRecordInput&, T&, const CContext&)>;
    /// @exceptionsonly
    using LegacyWriter =
        std::function<void(stream_detail::CRecordOutput&, const T&, const CContext&)>;
    /// @exceptionsonly
    CStreamRecordValue(LegacyReader read, LegacyWriter write,
                       std::optional<CBinaryTypeLayout> description = {})
        : m_description(std::move(description)) {
        if (!read || !write)
            throw CLegacyException("missing record value operation");
        m_read = [read = std::move(read)](auto& in, T& value, const CContext& c,
                                          CCallStackDebugContext& ctx) -> Status {
            return stream_detail::record_callback_impl(ctx, [&]() -> Status {
                read(in, value, c);
                return std::monostate{};
            });
        };
        m_write = [write = std::move(write)](auto& out, const T& value, const CContext& c,
                                             CCallStackDebugContext& ctx) -> Status {
            return stream_detail::record_callback_impl(ctx, [&]() -> Status {
                write(out, value, c);
                return std::monostate{};
            });
        };
    }
#endif
    const std::optional<CBinaryTypeLayout>& binaryDescription() const noexcept {
        return m_description;
    }
    Status readImpl(stream_detail::CRecordInput& in, T& value, const CContext& c,
                    CCallStackDebugContext& ctx) const {
        if (!m_read || !m_write)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "missing record value operation"));
        const auto result = m_read(in, value, c, ctx);
        if (result.encounteredError())
            return result;
        if (!in.m_stream)
            LO6RS_FAIL(ctx, CError(ErrorCode::INPUT_FAILURE, "record value read failed"));
        return std::monostate{};
    }
    Status writeImpl(stream_detail::CRecordOutput& out, const T& value, const CContext& c,
                     CCallStackDebugContext& ctx) const {
        if (!m_read || !m_write)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_STREAM_CONFIGURATION,
                                   "missing record value operation"));
        const auto result = m_write(out, value, c, ctx);
        if (result.encounteredError())
            return result;
        if (!out.m_stream)
            LO6RS_FAIL(ctx, CError(ErrorCode::OUTPUT_FAILURE, "record value write failed"));
        return std::monostate{};
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void read(stream_detail::CRecordInput& in, T& value, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)stream_detail::legacy_record_value(readImpl(in, value, c, ctx));
    }
    /// @exceptionsonly
    void write(stream_detail::CRecordOutput& out, const T& value, const CContext& c) const {
        CCallStackDebugContext ctx;
        (void)stream_detail::legacy_record_value(writeImpl(out, value, c, ctx));
    }
#endif
};
} // namespace lo6rs::serialization
