#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
// Owned native C-string value: disengaged is null, engaged empty is "".
// The pointer is borrowed, read-only, and invalidated by mutation/destruction.
class CString {
    std::optional<memory::String> value_;

public:
    CString() = default;
    explicit CString(const char* value)
        : CString(value ? CString(std::string_view(value)) : CString{}) {}
    explicit CString(std::string_view value) {
        if (value.find('\0') != std::string_view::npos)
            throw std::invalid_argument("embedded NUL in C string");
        value_.emplace(value);
    }
    const char* c_str() const noexcept {
        return value_ ? value_->c_str() : nullptr;
    }
    const std::optional<memory::String>& value() const noexcept {
        return value_;
    }
    bool operator==(const CString&) const = default;
};
} // namespace lo6rs

namespace lo6rs::serialization {
template <class F> struct Codec<CString, F> {
    static void write(std::ostream& s, const CString& value, const Context& c) {
        Codec<std::optional<memory::String>, F>::write(s, value.value(), c);
    }
    static CString read(std::istream& s, const Context& c) {
        auto value = Codec<std::optional<memory::String>, F>::read(s, c);
        return value ? CString(*value) : CString{};
    }
};
} // namespace lo6rs::serialization

namespace lo6rs {
class CStringType final : public CNativeType<CString> {
    std::size_t max_bytes_;
    bool nullable_;

public:
    CStringType(std::size_t max_bytes, bool nullable)
        : max_bytes_(max_bytes), nullable_(nullable) {}
    bool nullable() const noexcept override {
        return nullable_;
    }
    bool equals(const CType& other) const noexcept override {
        auto p = dynamic_cast<const CStringType*>(&other);
        return p && p->max_bytes_ == max_bytes_ && p->nullable_ == nullable_;
    }
    memory::any default_value() const override {
        return nullable_ ? CString{} : CString("");
    }
    void validate(const void* p) const override {
        auto& value = static_cast<const CString*>(p)->value();
        if (!value && !nullable_)
            throw std::invalid_argument("null C string not allowed");
        if (value && value->size() > max_bytes_)
            throw std::length_error("C string byte limit exceeded");
    }
    void restore_value(void* p, const memory::any& a) const override {
        auto next = memory::any_cast<const CString&>(a);
        *static_cast<CString*>(p) = std::move(next);
    }
    void read(std::istream& s, void* p, const serialization::Format& f,
              const serialization::Context& c) const override {
        auto limited = c;
        limited.max_string = std::min(c.max_string, max_bytes_);
        CNativeType<CString>::read(s, p, f, limited);
    }
};
inline TypedType<CString> cstring_type(std::size_t max_bytes, bool nullable = true) {
    return make_type<CStringType>(max_bytes, nullable);
}
} // namespace lo6rs
