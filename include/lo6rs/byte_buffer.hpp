/** @file
 * @brief Generic owned byte buffer and bulk-value descriptor.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
// Owned, provider-backed byte storage. Unlike a sequence of integers, this
// has a single bulk encoding and a separate resource budget.
struct CByteBuffer {
    memory::Vector<std::uint8_t> m_bytes;
    bool operator==(const CByteBuffer&) const = default;
};

} // namespace lo6rs

namespace lo6rs::serialization {
// Explicit specializations of these codecs can use arbitrary independent
// physical formats. Generic fallback uses a bounded hex string so even
// NUL-terminated custom string codecs are safe for arbitrary bytes.
template <class F> struct CCodec<CByteBuffer, F> {
    static constexpr bool RAW = std::same_as<F, CBinary> || std::same_as<F, CWire>;
    static void write(std::ostream& s, const CByteBuffer& v, const CContext& c) {
        auto n = v.m_bytes.size();
        if (n > c.limits().m_maxBlobBytes)
            throw CLegacyException("blob byte limit exceeded");
        if constexpr (RAW) {
            if (n > UINT32_MAX || n > std::size_t(std::numeric_limits<std::streamsize>::max()))
                throw CLegacyException("blob size exceeds binary encoding");
            CCodec<std::uint32_t, F>::write(s, static_cast<std::uint32_t>(n), c);
            if (n) {
                s.write(reinterpret_cast<const char*>(v.m_bytes.data()),
                        static_cast<std::streamsize>(n));
                if (!s)
                    throw CLegacyException("blob write failed");
            }
        } else {
            if (n > c.limits().m_maxString / 2)
                throw CLegacyException("hex blob string limit exceeded");
            constexpr char DIGITS[] = "0123456789abcdef";
            memory::String hex;
            hex.reserve(n * 2);
            for (auto b : v.m_bytes) {
                hex.push_back(DIGITS[b >> 4]);
                hex.push_back(DIGITS[b & 15]);
            }
            CCodec<memory::String, F>::write(s, hex, c);
        }
    }
    static CByteBuffer read(std::istream& s, const CContext& c) {
        CByteBuffer v;
        if constexpr (RAW) {
            auto n = CCodec<std::uint32_t, F>::read(s, c);
            if (n > c.limits().m_maxBlobBytes ||
                n > std::size_t(std::numeric_limits<std::streamsize>::max()))
                throw CLegacyException("blob byte limit exceeded");
            v.m_bytes.resize(n);
            if (n &&
                !s.read(reinterpret_cast<char*>(v.m_bytes.data()), static_cast<std::streamsize>(n)))
                throw CLegacyException("truncated blob");
        } else {
            auto limited = c;
            limited.limits().m_maxString =
                std::min(c.limits().m_maxString, c.limits().m_maxBlobBytes > SIZE_MAX / 2
                                                     ? SIZE_MAX
                                                     : c.limits().m_maxBlobBytes * 2);
            auto hex = CCodec<memory::String, F>::read(s, limited);
            if (hex.size() % 2 || hex.size() / 2 > c.limits().m_maxBlobBytes)
                throw CLegacyException("invalid hex blob size");
            auto digit = [](char ch) -> unsigned {
                if (ch >= '0' && ch <= '9')
                    return ch - '0';
                if (ch >= 'a' && ch <= 'f')
                    return ch - 'a' + 10;
                if (ch >= 'A' && ch <= 'F')
                    return ch - 'A' + 10;
                throw CLegacyException("invalid hex blob digit");
            };
            v.m_bytes.reserve(hex.size() / 2);
            for (std::size_t i = 0; i < hex.size(); i += 2)
                v.m_bytes.push_back(
                    static_cast<std::uint8_t>((digit(hex[i]) << 4) | digit(hex[i + 1])));
        }
        return v;
    }
};
} // namespace lo6rs::serialization

namespace lo6rs {
class CByteBufferType final : public CNativeTypeBase<CByteBuffer> {
public:
    LO6RS_DECLARE_NATIVE_CAST(CByteBufferType, CNativeTypeBase<CByteBuffer>);
    bool equals(const CType& rhs) const noexcept override {
        return object_cast<const CByteBufferType>(&rhs) != nullptr;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::BLOB;
    }
    // Copy before replacing storage, preserving the old value on allocation failure.
    void restoreValue(void* ptr, const memory::any& value) const override {
        auto next = memory::any_cast<const CByteBuffer&>(value);
        *static_cast<CByteBuffer*>(ptr) = std::move(next);
    }
};
inline TypedType<CByteBuffer> byte_buffer_type() {
    return make_type<CByteBufferType>();
}
} // namespace lo6rs
