#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
// Owned native C-string value: disengaged is null, engaged empty is "".
// The pointer is borrowed, read-only, and invalidated by mutation/destruction.
class CString {
    std::optional<memory::String> m_value;

public:
    CString() = default;
    explicit CString(const char* pValue)
        : CString(pValue ? CString(std::string_view(pValue)) : CString{}) {}
    explicit CString(std::string_view value) {
        if (value.find('\0') != std::string_view::npos)
            throw std::invalid_argument("embedded NUL in C string");
        m_value.emplace(value);
    }
    const char* c_str() const noexcept {
        return m_value ? m_value->c_str() : nullptr;
    }
    const std::optional<memory::String>& value() const noexcept {
        return m_value;
    }
    bool operator==(const CString&) const = default;
};
} // namespace lo6rs

namespace lo6rs::serialization {
template <class F> struct CCodec<CString, F> {
    static void write(std::ostream& s, const CString& value, const CContext& c) {
        CCodec<std::optional<memory::String>, F>::write(s, value.value(), c);
    }
    static CString read(std::istream& s, const CContext& c) {
        auto value = CCodec<std::optional<memory::String>, F>::read(s, c);
        return value ? CString(*value) : CString{};
    }
};
} // namespace lo6rs::serialization

namespace lo6rs {
class CStringType final : public CNativeType<CString> {
    std::size_t m_maxBytes;
    bool m_nullable;

public:
    CStringType(std::size_t max_bytes, bool nullable)
        : m_maxBytes(max_bytes), m_nullable(nullable) {}
    bool nullable() const noexcept override {
        return m_nullable;
    }
    bool equals(const CType& other) const noexcept override {
        auto pP = dynamic_cast<const CStringType*>(&other);
        return pP && pP->m_maxBytes == m_maxBytes && pP->m_nullable == m_nullable;
    }
    memory::any defaultValue() const override {
        return m_nullable ? CString{} : CString("");
    }
    void validate(const void* pP) const override {
        auto& value = static_cast<const CString*>(pP)->value();
        if (!value && !m_nullable)
            throw std::invalid_argument("null C string not allowed");
        if (value && value->size() > m_maxBytes)
            throw std::length_error("C string byte limit exceeded");
    }
    void restoreValue(void* pP, const memory::any& a) const override {
        auto next = memory::any_cast<const CString&>(a);
        *static_cast<CString*>(pP) = std::move(next);
    }
    void read(std::istream& s, void* pP, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto limited = c;
        limited.m_maxString = std::min(c.m_maxString, m_maxBytes);
        CNativeType<CString>::read(s, pP, f, limited);
    }
};
inline TypedType<CString> cstring_type(std::size_t max_bytes, bool nullable = true) {
    return make_type<CStringType>(max_bytes, nullable);
}
} // namespace lo6rs
