/** @file
 * @brief Ordered string pool and bounded offset-directory encoding.
 */
#pragma once
#include <lo6rs/binary/policies.hpp>
#include <lo6rs/formats/context.hpp>
#include <lo6rs/formats/string_read.hpp>
#include <lo6rs/stream/indices.hpp>
#include <lo6rs/stream/string_pool.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <lo6rs/stream/dictionary.hpp>
#include <sstream>

namespace lo6rs::serialization::binary_detail {
/// Document-local ordered string pool. Views are borrowed until the pool changes.
class CStringDictionary final : public CStreamStringPool {
    BinaryOffsetEncoding m_offsetsEncoding;
    const CStreamIndexCodec& m_index;
    memory::Vector<std::size_t> m_offsets;
    std::string m_blob;
    CStreamDictionary<memory::String, memory::CStringHash, std::equal_to<>> m_strings;
    bool m_fixed = false;

    bool initialized() const noexcept {
        return m_fixed || !m_offsets.empty() || !m_blob.empty();
    }
    CResult<unsigned> offsetWidth(CCallStackDebugContext& context) const {
        switch (m_offsetsEncoding) {
        case BinaryOffsetEncoding::FIXED32:
            return 4u;
        case BinaryOffsetEncoding::FIXED64:
            return 8u;
        }
        LO6RS_FAIL(context, CError("invalid binary string offset encoding"));
    }
    std::string_view lookupExisting(std::size_t id) const noexcept {
        // Only used for a checked ID or a loop over valid, published offsets.
        const auto start = m_offsets[id];
        const auto end = id + 1 == m_offsets.size() ? m_blob.size() : m_offsets[id + 1];
        return std::string_view(m_blob).substr(start, end - start);
    }
    void publish(CStringDictionary& candidate) noexcept {
        static_assert(noexcept(m_offsets = std::move(candidate.m_offsets)));
        static_assert(noexcept(m_blob = std::move(candidate.m_blob)));
        static_assert(noexcept(m_strings = std::move(candidate.m_strings)));
        m_offsets = std::move(candidate.m_offsets);
        m_blob = std::move(candidate.m_blob);
        m_strings = std::move(candidate.m_strings);
        m_fixed = true;
    }

public:
    CStringDictionary(BinaryOffsetEncoding offsets_encoding, const CStreamIndexCodec& index)
        : m_offsetsEncoding(offsets_encoding), m_index(index) {}
    CResult<std::size_t> internStringImpl(std::string_view value, const CContext& c,
                                         CCallStackDebugContext& context) override {
        CCallStackDebugContext::CFrame frame(context, {"intern Binary string"});
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(context, CError("binary string limit exceeded"));
        if (auto found = m_strings.find(value))
            return *found;
        if (m_fixed) {
            // Decoded dictionaries need no permanent duplicate key storage.
            // An uncommon intern request against one can look up the fixed
            // offsets without modifying the reader pool.
            if (m_strings.empty())
                for (std::size_t i = 0; i < m_offsets.size(); ++i)
                    if (lookupExisting(i) == value)
                        return i;
            LO6RS_FAIL(context, CError("string absent from fixed binary dictionary"));
        }
        if (m_offsets.size() >= c.limits().m_maxCollection ||
            m_offsets.size() >= m_offsets.max_size() ||
            m_blob.size() > c.limits().m_maxGraphBytes ||
            value.size() > c.limits().m_maxGraphBytes - m_blob.size() ||
            value.size() > m_blob.max_size() - m_blob.size() ||
            value.size() > memory::String{}.max_size())
            LO6RS_FAIL(context, CError("binary string dictionary budget exceeded"));
        // Copy the key before appending: the supplied view may alias the pool.
        memory::String key(value);
        const auto original_size = m_blob.size();
        m_offsets.push_back(original_size);
        struct CRollback {
            memory::Vector<std::size_t>& m_offsets;
            std::string& m_blob;
            std::size_t m_originalSize;
            bool m_bCommitted = false;
            ~CRollback() noexcept {
                if (!m_bCommitted) {
                    m_offsets.pop_back();
                    m_blob.resize(m_originalSize);
                }
            }
        } rollback{m_offsets, m_blob, original_size};
        m_blob.append(key.data(), key.size());
        const auto id = m_strings.appendImpl(std::move(key), c.limits().m_maxCollection, context);
        if (id.encounteredError())
            return id;
        rollback.m_bCommitted = true;
        return id;
    }
    /// Install an ordered, immutable logical mapping in a fresh session.
    /// Reject duplicates and limits before publishing the candidate.
    CResult<std::monostate> installFixedImpl(const memory::Vector<std::string>& entries,
                                            const CContext& c, CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"install fixed Binary string dictionary"});
        if (initialized())
            LO6RS_FAIL(context, CError("binary string dictionary already initialized"));
        CStringDictionary candidate(m_offsetsEncoding, m_index);
        for (const auto& entry : entries) {
            const auto expected = candidate.m_offsets.size();
            const auto id = candidate.internStringImpl(entry, c, context);
            if (id.encounteredError())
                return CResult<std::monostate>::propagateFailure(id);
            if (id.value() != expected)
                LO6RS_FAIL(context, CError("duplicate fixed binary dictionary entry"));
        }
        publish(candidate);
        return std::monostate{};
    }
    /// Borrow the exact byte spelling associated with an encounter-order ID.
    CResult<std::string_view> lookupStringImpl(std::size_t id,
                                               CCallStackDebugContext& context) const override {
        if (id >= m_offsets.size())
            LO6RS_FAIL(context, CError("invalid binary string index"));
        return lookupExisting(id);
    }
    /// Encode the count, offset directory and blob within the complete section budget.
    CResult<std::string> encodeStringsImpl(const CContext& c,
                                           CCallStackDebugContext& context) const {
        CCallStackDebugContext::CFrame frame(context, {"encode Binary string dictionary"});
        const auto width_result = offsetWidth(context);
        if (width_result.encounteredError())
            return CResult<std::string>::propagateFailure(width_result);
        const auto width = width_result.value();
        const auto limit = std::min(c.limits().m_maxGraphBytes, std::string{}.max_size());
        if (m_offsets.size() > c.limits().m_maxCollection ||
            m_offsets.size() >= limit / width ||
            m_blob.size() > limit - (m_offsets.size() + 1) * width)
            LO6RS_FAIL(context, CError("binary string dictionary byte limit exceeded"));
        if (width == 4 && m_blob.size() > UINT32_MAX)
            LO6RS_FAIL(context, CError("32-bit string offset overflow"));
        std::stringbuf buffer;
        auto remaining = limit;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        auto status = m_index.writeImpl(out, m_offsets.size(), context);
        if (status.encounteredError())
            return CResult<std::string>::propagateFailure(status);
        // N starts plus terminal offset. Equal adjacent offsets encode empty strings.
        auto put_offset = [&](std::size_t offset) {
            return width == 4 ? detail::write_fixed_impl(out, static_cast<std::uint32_t>(offset), context)
                              : detail::write_fixed_impl(out, static_cast<std::uint64_t>(offset), context);
        };
        for (auto offset : m_offsets) {
            auto result = put_offset(offset);
            if (result.encounteredError())
                return CResult<std::string>::propagateFailure(result);
        }
        auto terminal = put_offset(m_blob.size());
        if (terminal.encounteredError())
            return CResult<std::string>::propagateFailure(terminal);
        auto payload = detail::write_bytes_impl(out, m_blob, context);
        if (payload.encounteredError())
            return CResult<std::string>::propagateFailure(payload);
        return std::move(buffer).str();
    }
    /// Decode and validate a complete section before publishing a fixed reader pool.
    /// Failure leaves the original pool untouched, including its initialization state.
    CResult<std::monostate> decodeStringsImpl(std::string_view bytes, const CContext& c,
                                             CCallStackDebugContext& context) {
        CCallStackDebugContext::CFrame frame(context, {"decode Binary string dictionary"});
        if (initialized())
            LO6RS_FAIL(context, CError("binary string dictionary already initialized"));
        if (bytes.size() > c.limits().m_maxGraphBytes)
            LO6RS_FAIL(context, CError("binary string dictionary byte limit exceeded"));
        const auto width_result = offsetWidth(context);
        if (width_result.encounteredError())
            return CResult<std::monostate>::propagateFailure(width_result);
        const auto width = width_result.value();
        std::istringstream in{std::string(bytes)};
        const auto count = m_index.readImpl(in, context);
        if (count.encounteredError())
            return CResult<std::monostate>::propagateFailure(count);
        const auto n = count.value();
        if (n > c.limits().m_maxCollection)
            LO6RS_FAIL(context, CError("binary dictionary collection limit exceeded"));
        // The count codec must leave the stream at the directory. Check the
        // actual remaining bytes, not just the original section length.
        const auto available = in.rdbuf()->in_avail();
        if (!in || available < 0 || n >= static_cast<std::size_t>(available) / width ||
            n > m_offsets.max_size())
            LO6RS_FAIL(context, CError("truncated binary string directory"));
        CStringDictionary candidate(m_offsetsEncoding, m_index);
        auto get_offset = [&]() -> CResult<std::uint64_t> {
            if (width == 8)
                return detail::read_fixed_impl<std::uint64_t>(in, context);
            const auto result = detail::read_fixed_impl<std::uint32_t>(in, context);
            if (result.encounteredError())
                return CResult<std::uint64_t>::propagateFailure(result);
            return result.value();
        };
        for (std::size_t i = 0; i < n; ++i) {
            const auto offset = get_offset();
            if (offset.encounteredError())
                return CResult<std::monostate>::propagateFailure(offset);
            if (offset.value() > bytes.size() ||
                (i ? offset.value() < candidate.m_offsets.back() : offset.value() != 0))
                LO6RS_FAIL(context, CError("invalid binary string offset"));
            candidate.m_offsets.push_back(static_cast<std::size_t>(offset.value()));
        }
        const auto end = get_offset();
        if (end.encounteredError())
            return CResult<std::monostate>::propagateFailure(end);
        const auto payload_available = in.rdbuf()->in_avail();
        if (payload_available < 0 || end.value() != static_cast<std::uint64_t>(payload_available) ||
            (n ? end.value() < candidate.m_offsets.back() : end.value() != 0))
            LO6RS_FAIL(context, CError("invalid terminal string offset or section extent"));
        auto payload = detail::read_sized_string_impl(in, static_cast<std::size_t>(end.value()),
            c.limits().m_maxGraphBytes, std::string{}, context);
        if (payload.encounteredError())
            return CResult<std::monostate>::propagateFailure(payload);
        candidate.m_blob = ::lo6rs::detail::take_fresh_success(std::move(payload));
        {
            memory::UnorderedSet<std::string_view> unique;
            for (std::size_t i = 0; i < n; ++i) {
                auto v = candidate.lookupExisting(i);
                if (v.size() > c.limits().m_maxString || !unique.insert(v).second)
                    LO6RS_FAIL(context, CError("invalid or duplicate pooled string"));
            }
        }
        publish(candidate);
        return std::monostate{};
    }
    [[nodiscard]] CResult<std::monostate> tryInstallFixed(const memory::Vector<std::string>& entries,
                                                        const CContext& c) {
        CCallStackDebugContext context;
        return installFixedImpl(entries, c, context);
    }
    [[nodiscard]] CResult<std::string> tryEncodeStrings(const CContext& c) const {
        CCallStackDebugContext context;
        return encodeStringsImpl(c, context);
    }
    [[nodiscard]] CResult<std::monostate> tryDecodeStrings(std::string_view bytes, const CContext& c) {
        CCallStackDebugContext context;
        return decodeStringsImpl(bytes, c, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Existing Binary session callers still use legacy CError exceptions.
    void installFixed(const memory::Vector<std::string>& entries, const CContext& c) {
        (void)detail::legacy_result_value(tryInstallFixed(entries, c));
    }
    std::string encodeStrings(const CContext& c) const {
        return detail::legacy_result_value(tryEncodeStrings(c));
    }
    void decodeStrings(std::string_view bytes, const CContext& c) {
        (void)detail::legacy_result_value(tryDecodeStrings(bytes, c));
    }
#endif
    /// Copy ordered dictionary evidence for inspection or lossless replay.
    memory::Vector<std::string> snapshot() const {
        memory::Vector<std::string> result;
        for (std::size_t i = 0; i < m_offsets.size(); ++i)
            result.emplace_back(lookupExisting(i));
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
