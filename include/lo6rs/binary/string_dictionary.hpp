/** @file
 * @brief Ordered string pool and bounded offset-directory encoding.
 */
#pragma once
#include <lo6rs/binary/policies.hpp>
#include <lo6rs/stream/strings.hpp>
#include <lo6rs/formats/numbers.hpp>
#include <lo6rs/binary/io.hpp>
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
    void put_index(std::ostream& out, std::size_t n) const {
        m_index.write(out, n);
    }

public:
    CStringDictionary(BinaryOffsetEncoding offsets_encoding, const CStreamIndexCodec& index)
        : m_offsetsEncoding(offsets_encoding), m_index(index) {}
    std::size_t intern_string(std::string_view value, const CContext& c) override {
        if (value.size() > c.max_string)
            throw CError("binary string limit exceeded");
        if (auto found = m_strings.find(value))
            return *found;
        if (m_offsets.size() >= c.max_collection || m_blob.size() > c.max_graph_bytes ||
            value.size() > c.max_graph_bytes - m_blob.size())
            throw CError("binary string dictionary budget exceeded");
        auto id = m_strings.append(memory::String(value), c.max_collection);
        m_offsets.push_back(m_blob.size());
        m_blob.append(value);
        return id;
    }
    /// Borrow the exact byte spelling associated with an encounter-order ID.
    std::string_view lookup_string(std::size_t id) const override {
        if (id >= m_offsets.size())
            throw CError("invalid binary string index");
        auto start = m_offsets[id];
        auto end = id + 1 == m_offsets.size() ? m_blob.size() : m_offsets[id + 1];
        return std::string_view(m_blob).substr(start, end - start);
    }
    /// Encode the count, offset directory and blob within the complete section budget.
    std::string encode_strings(const CContext& c) const {
        auto width = m_offsetsEncoding == BinaryOffsetEncoding::FIXED32 ? 4u : 8u;
        if (m_offsets.size() >= c.max_graph_bytes / width ||
            m_blob.size() > c.max_graph_bytes - (m_offsets.size() + 1) * width)
            throw CError("binary string dictionary byte limit exceeded");
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        // N starts plus terminal offset. Equal adjacent offsets encode empty strings.
        put_index(out, m_offsets.size());
        auto put_offset = [&](std::size_t offset) {
            if (width == 4) {
                if (offset > UINT32_MAX)
                    throw CError("32-bit string offset overflow");
                detail::fixed_write(out, static_cast<std::uint32_t>(offset));
            } else
                detail::fixed_write(out, static_cast<std::uint64_t>(offset));
        };
        for (auto offset : m_offsets)
            put_offset(offset);
        put_offset(m_blob.size());
        detail::literal(out, m_blob);
        return std::move(buffer).str();
    }
    /// Decode into a fresh reader pool; reject duplicate entries and malformed offsets.
    void decode_strings(std::string_view bytes, const CContext& c) {
        if (bytes.size() > c.max_graph_bytes)
            throw CError("binary string dictionary byte limit exceeded");
        std::istringstream in{std::string(bytes)};
        auto n = read_dictionary_count(in, m_index, c);
        auto width = m_offsetsEncoding == BinaryOffsetEncoding::FIXED32 ? 4u : 8u;
        if (n >= bytes.size() / width)
            throw CError("truncated binary string directory");
        auto get_offset = [&]() -> std::uint64_t {
            return width == 4 ? detail::fixed_read<std::uint32_t>(in)
                              : detail::fixed_read<std::uint64_t>(in);
        };
        for (std::size_t i = 0; i < n; ++i) {
            auto offset = get_offset();
            if (offset > bytes.size() || (i ? offset < m_offsets.back() : offset != 0))
                throw CError("invalid binary string offset");
            m_offsets.push_back(static_cast<std::size_t>(offset));
        }
        auto end = get_offset();
        if (end > bytes.size() || (n ? end < m_offsets.back() : end != 0))
            throw CError("invalid terminal string offset");
        m_blob = bytes_read(in, static_cast<std::size_t>(end), c.max_graph_bytes);
        require_end(in);
        memory::UnorderedSet<std::string_view> unique;
        for (std::size_t i = 0; i < n; ++i) {
            auto v = lookup_string(i);
            if (v.size() > c.max_string || !unique.insert(v).second)
                throw CError("invalid or duplicate pooled string");
        }
    }
    /// Copy ordered dictionary evidence for inspection or lossless replay.
    memory::Vector<std::string> snapshot() const {
        memory::Vector<std::string> result;
        for (std::size_t i = 0; i < m_offsets.size(); ++i)
            result.emplace_back(lookup_string(i));
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
