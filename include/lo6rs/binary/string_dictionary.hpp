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
class StringDictionary final : public CStreamStringPool {
    BinaryOffsetEncoding offsets_encoding_;
    const CStreamIndexCodec& index_;
    memory::Vector<std::size_t> offsets_;
    std::string blob_;
    CStreamDictionary<memory::String, memory::CStringHash, std::equal_to<>> strings_;
    void put_index(std::ostream& out, std::size_t n) const {
        index_.write(out, n);
    }

public:
    StringDictionary(BinaryOffsetEncoding offsets_encoding, const CStreamIndexCodec& index)
        : offsets_encoding_(offsets_encoding), index_(index) {}
    std::size_t intern_string(std::string_view value, const Context& c) override {
        if (value.size() > c.max_string)
            throw Error("binary string limit exceeded");
        if (auto found = strings_.find(value))
            return *found;
        if (offsets_.size() >= c.max_collection || blob_.size() > c.max_graph_bytes ||
            value.size() > c.max_graph_bytes - blob_.size())
            throw Error("binary string dictionary budget exceeded");
        auto id = strings_.append(memory::String(value), c.max_collection);
        offsets_.push_back(blob_.size());
        blob_.append(value);
        return id;
    }
    /// Borrow the exact byte spelling associated with an encounter-order ID.
    std::string_view lookup_string(std::size_t id) const override {
        if (id >= offsets_.size())
            throw Error("invalid binary string index");
        auto start = offsets_[id];
        auto end = id + 1 == offsets_.size() ? blob_.size() : offsets_[id + 1];
        return std::string_view(blob_).substr(start, end - start);
    }
    /// Encode the count, offset directory and blob within the complete section budget.
    std::string encode_strings(const Context& c) const {
        auto width = offsets_encoding_ == BinaryOffsetEncoding::FIXED32 ? 4u : 8u;
        if (offsets_.size() >= c.max_graph_bytes / width ||
            blob_.size() > c.max_graph_bytes - (offsets_.size() + 1) * width)
            throw Error("binary string dictionary byte limit exceeded");
        std::stringbuf buffer;
        auto remaining = c.max_graph_bytes;
        detail::CLimitedOutput bounded(&buffer, remaining);
        std::ostream out(&bounded);
        // N starts plus terminal offset. Equal adjacent offsets encode empty strings.
        put_index(out, offsets_.size());
        auto put_offset = [&](std::size_t offset) {
            if (width == 4) {
                if (offset > UINT32_MAX)
                    throw Error("32-bit string offset overflow");
                detail::fixed_write(out, static_cast<std::uint32_t>(offset));
            } else
                detail::fixed_write(out, static_cast<std::uint64_t>(offset));
        };
        for (auto offset : offsets_)
            put_offset(offset);
        put_offset(blob_.size());
        detail::literal(out, blob_);
        return std::move(buffer).str();
    }
    /// Decode into a fresh reader pool; reject duplicate entries and malformed offsets.
    void decode_strings(std::string_view bytes, const Context& c) {
        if (bytes.size() > c.max_graph_bytes)
            throw Error("binary string dictionary byte limit exceeded");
        std::istringstream in{std::string(bytes)};
        auto n = read_dictionary_count(in, index_, c);
        auto width = offsets_encoding_ == BinaryOffsetEncoding::FIXED32 ? 4u : 8u;
        if (n >= bytes.size() / width)
            throw Error("truncated binary string directory");
        auto get_offset = [&]() -> std::uint64_t {
            return width == 4 ? detail::fixed_read<std::uint32_t>(in)
                              : detail::fixed_read<std::uint64_t>(in);
        };
        for (std::size_t i = 0; i < n; ++i) {
            auto offset = get_offset();
            if (offset > bytes.size() || (i ? offset < offsets_.back() : offset != 0))
                throw Error("invalid binary string offset");
            offsets_.push_back(static_cast<std::size_t>(offset));
        }
        auto end = get_offset();
        if (end > bytes.size() || (n ? end < offsets_.back() : end != 0))
            throw Error("invalid terminal string offset");
        blob_ = bytes_read(in, static_cast<std::size_t>(end), c.max_graph_bytes);
        require_end(in);
        memory::UnorderedSet<std::string_view> unique;
        for (std::size_t i = 0; i < n; ++i) {
            auto v = lookup_string(i);
            if (v.size() > c.max_string || !unique.insert(v).second)
                throw Error("invalid or duplicate pooled string");
        }
    }
    /// Copy ordered dictionary evidence for inspection or lossless replay.
    memory::Vector<std::string> snapshot() const {
        memory::Vector<std::string> result;
        for (std::size_t i = 0; i < offsets_.size(); ++i)
            result.emplace_back(lookup_string(i));
        return result;
    }
};
} // namespace lo6rs::serialization::binary_detail
