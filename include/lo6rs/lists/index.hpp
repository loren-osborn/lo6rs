/** @file
 * @brief Strongly typed positional list indices and their bare codec.
 */
#pragma once
#include <lo6rs/formats/value_codecs.hpp>
#include <cstdint>
#include <memory>

namespace lo6rs {
/// A non-retaining positional identity, distinguished by its tag.
template <class Tag> class CListIndex {
    std::int32_t m_value = -1;

public:
    constexpr CListIndex() = default;
    explicit constexpr CListIndex(std::int32_t v) : m_value(v) {}
    constexpr std::int32_t value() const noexcept {
        return m_value;
    }
    constexpr bool isNull() const noexcept {
        return m_value == -1;
    }
    constexpr bool operator==(const CListIndex&) const noexcept = default;
};
/// Named-list reference which keeps a context-owned list alive. The compact
/// CListIndex remains the explicitly positional, non-owning value type.
template <class Tag> class CContextListIndex {
    CListIndex<Tag> m_index;
    std::shared_ptr<CListBase> m_pOwner;

public:
    CContextListIndex() = default;
    explicit CContextListIndex(std::int32_t value, std::shared_ptr<CListBase> owner_ptr = {})
        : m_index(value), m_pOwner(std::move(owner_ptr)) {}
    std::int32_t value() const noexcept {
        return m_index.value();
    }
    bool isNull() const noexcept {
        return m_index.isNull();
    }
    CListIndex<Tag> position() const noexcept {
        return m_index;
    }
    const std::shared_ptr<CListBase>& owner() const noexcept {
        return m_pOwner;
    }
    bool operator==(const CContextListIndex&) const noexcept = default;
};
namespace serialization {
// A context-owning index requires a named-list descriptor for serialization.
// A bare positional codec must not silently discard catalog identity.
template <class Tag>
inline constexpr const char* native_codec_descriptor_error<CContextListIndex<Tag>> =
    "contextual list index requires a named-list descriptor";
template <class Tag, class F> struct CCodec<CContextListIndex<Tag>, F> {
    static void write(std::ostream&, const CContextListIndex<Tag>&, const CContext&) {
        throw CLegacyException(native_codec_descriptor_error<CContextListIndex<Tag>>);
    }
    static CContextListIndex<Tag> read(std::istream&, const CContext&) {
        throw CLegacyException(native_codec_descriptor_error<CContextListIndex<Tag>>);
    }
};
// A bare index codec is for explicitly positional data. A list-item descriptor
// overrides it with stable named identity, including when nested in collections.
template <class Tag, class F> struct CCodec<CListIndex<Tag>, F> {
    static void write(std::ostream& s, const CListIndex<Tag>& v, const CContext& c) {
        CCodec<std::int32_t, F>::write(s, v.value(), c);
    }
    static CListIndex<Tag> read(std::istream& s, const CContext& c) {
        return CListIndex<Tag>{CCodec<std::int32_t, F>::read(s, c)};
    }
};
} // namespace serialization
} // namespace lo6rs
