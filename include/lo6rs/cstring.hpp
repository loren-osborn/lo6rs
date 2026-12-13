#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
// Owned native C-string value: disengaged is null, engaged empty is "".
// The pointer is borrowed, read-only, and invalidated by mutation/destruction.
class CString {
    std::optional<memory::String> m_value;

public:
    CString() = default;
    explicit CString(const char* value_ptr)
        : CString(value_ptr ? CString(std::string_view(value_ptr)) : CString{}) {}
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
class CStringType final : public CCapabilityType<CStringType, CNativeTypeBase<CString>> {
    std::size_t m_maxBytes;
    bool m_bNullable;

public:
    CStringType(std::size_t max_bytes, bool nullable_bool)
        : m_maxBytes(max_bytes), m_bNullable(nullable_bool) {}
    /// Maximum permitted content bytes, excluding the terminating NUL.
    std::size_t maxBytes() const noexcept {
        return m_maxBytes;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    bool equals(const CType& other) const noexcept override {
        auto ptr = object_cast<const CStringType>(&other);
        return ptr && ptr->m_maxBytes == m_maxBytes && ptr->m_bNullable == m_bNullable;
    }
    memory::any defaultValue() const override {
        return m_bNullable ? CString{} : CString("");
    }
    void validate(const void* ptr) const override {
        auto& value = static_cast<const CString*>(ptr)->value();
        if (!value && !m_bNullable)
            throw std::invalid_argument("null C string not allowed");
        if (value && value->size() > m_maxBytes)
            throw std::length_error("C string byte limit exceeded");
    }
    void restoreValue(void* ptr, const memory::any& a) const override {
        auto next = memory::any_cast<const CString&>(a);
        *static_cast<CString*>(ptr) = std::move(next);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        auto limited = c;
        limited.limits().m_maxString = std::min(c.limits().m_maxString, m_maxBytes);
        CNativeTypeBase<CString>::read(s, ptr, f, limited);
    }
};
inline TypedType<CString> cstring_type(std::size_t max_bytes, bool nullable_bool = true) {
    return make_type<CStringType>(max_bytes, nullable_bool);
}
} // namespace lo6rs
