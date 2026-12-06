#pragma once

#include <ilcpl/type_catalog.hpp>

#include <algorithm>
#include <string>
#include <string_view>

namespace ilcpl {

namespace detail {

struct CFundamentalName {
    std::string_view m_name;
    CTypeId m_id;
};

inline constexpr CFundamentalName FUNDAMENTAL_NAMES[] = {
    {"void", type_id<void>()},
    {"bool", type_id<bool>()},
    {"char", type_id<char>()},
    {"signed char", type_id<signed char>()},
    {"unsigned char", type_id<unsigned char>()},
    {"wchar_t", type_id<wchar_t>()},
    {"char8_t", type_id<char8_t>()},
    {"char16_t", type_id<char16_t>()},
    {"char32_t", type_id<char32_t>()},
    {"short", type_id<short>()},
    {"unsigned short", type_id<unsigned short>()},
    {"int", type_id<int>()},
    {"unsigned int", type_id<unsigned int>()},
    {"long", type_id<long>()},
    {"unsigned long", type_id<unsigned long>()},
    {"long long", type_id<long long>()},
    {"unsigned long long", type_id<unsigned long long>()},
    {"float", type_id<float>()},
    {"double", type_id<double>()},
    {"long double", type_id<long double>()},
    {"std::nullptr_t", type_id<std::nullptr_t>()},
};

inline bool identifier_start(char c) noexcept {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

inline bool identifier_character(char c) noexcept {
    return identifier_start(c) || (c >= '0' && c <= '9');
}

inline bool space(char c) noexcept {
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

inline bool cv_word(std::string_view word) noexcept {
    return word == "const" || word == "volatile";
}

inline bool fundamental_word(std::string_view word) noexcept {
    return word == "signed" || word == "unsigned" || word == "short" || word == "long" ||
           word == "int" || word == "char" || word == "double" || word == "float" ||
           word == "void" || word == "bool" || word == "wchar_t" || word == "char8_t" ||
           word == "char16_t" || word == "char32_t";
}

// The keys are sorted specifier sequences; the values are canonical spellings.
// Sorting handles all legal reorderings without accepting duplicate specifiers.
inline std::string_view fundamental_spelling(std::string_view key) noexcept {
    constexpr std::pair<std::string_view, std::string_view> ALIASES[] = {
        {"signed", "int"},
        {"int signed", "int"},
        {"unsigned", "unsigned int"},
        {"int unsigned", "unsigned int"},
        {"char signed", "signed char"},
        {"char unsigned", "unsigned char"},
        {"short", "short"},
        {"int short", "short"},
        {"short signed", "short"},
        {"int short signed", "short"},
        {"short unsigned", "unsigned short"},
        {"int short unsigned", "unsigned short"},
        {"long", "long"},
        {"int long", "long"},
        {"long signed", "long"},
        {"int long signed", "long"},
        {"long unsigned", "unsigned long"},
        {"int long unsigned", "unsigned long"},
        {"long long", "long long"},
        {"int long long", "long long"},
        {"long long signed", "long long"},
        {"int long long signed", "long long"},
        {"long long unsigned", "unsigned long long"},
        {"int long long unsigned", "unsigned long long"},
        {"double long", "long double"},
    };
    for (const auto& [alias, name] : ALIASES)
        if (alias == key)
            return name;
    if (key.find(' ') == std::string_view::npos && key != "signed" && key != "unsigned" &&
        fundamental_word(key))
        return key;
    return {};
}

struct CQualifiers {
    bool m_bIsConst = false;
    bool m_bIsVolatile = false;

    bool add(std::string_view word) noexcept {
        bool& flag_bool = word == "const" ? m_bIsConst : m_bIsVolatile;
        if (flag_bool)
            return false;
        flag_bool = true;
        return true;
    }

    void append(std::pmr::string& result) const {
        if (m_bIsConst)
            result += " const";
        if (m_bIsVolatile)
            result += " volatile";
    }
};

/// Normalize the supported C++ spelling subset, without consulting a catalog.
inline std::pmr::string normalize_type_name(std::string_view input,
                                            std::pmr::memory_resource* resource_ptr) {
    std::pmr::vector<std::string_view> tokens(resource_ptr);
    for (std::size_t i = 0; i < input.size();) {
        const auto start = i;
        const char c = input[i++];
        if (space(c))
            continue;
        if (identifier_start(c)) {
            while (i < input.size() && identifier_character(input[i]))
                ++i;
        } else if (c == ':' || c == '&') {
            if (i < input.size() && input[i] == c)
                ++i;
            else if (c == ':')
                return std::pmr::string(resource_ptr);
        } else if (c != '*') {
            return std::pmr::string(resource_ptr);
        }
        tokens.push_back(input.substr(start, i - start));
    }
    std::pmr::string result(resource_ptr);
    std::size_t first = 0;
    std::size_t end = 0;
    while (end < tokens.size() && tokens[end] != "*" && tokens[end] != "&" && tokens[end] != "&&")
        ++end;
    std::size_t last = end;
    CQualifiers base_cv;
    while (first < last && cv_word(tokens[first]))
        if (!base_cv.add(tokens[first++]))
            return result;
    while (first < last && cv_word(tokens[last - 1]))
        if (!base_cv.add(tokens[--last]))
            return result;
    if (first == last)
        return result;
    if (fundamental_word(tokens[first])) {
        for (std::size_t i = first; i < last; ++i)
            if (!fundamental_word(tokens[i]))
                return result;
        std::sort(tokens.begin() + first, tokens.begin() + last);
        std::pmr::string key(resource_ptr);
        for (std::size_t i = first; i < last; ++i) {
            if (!key.empty())
                key += ' ';
            key += tokens[i];
        }
        const auto spelling = fundamental_spelling(key);
        if (spelling.empty())
            return result;
        result = spelling;
    } else {
        if (tokens[first] == "::")
            ++first;
        bool expect_identifier_bool = true;
        for (std::size_t i = first; i < last; ++i) {
            const auto word = tokens[i];
            if (expect_identifier_bool
                    ? (!identifier_start(word.front()) || cv_word(word) || fundamental_word(word))
                    : word != "::")
                return std::pmr::string(resource_ptr);
            result += word;
            expect_identifier_bool = !expect_identifier_bool;
        }
        if (expect_identifier_bool)
            return std::pmr::string(resource_ptr);
    }
    base_cv.append(result);
    for (std::size_t i = end; i < tokens.size();) {
        const auto token = tokens[i++];
        if (token == "*" && !result.empty()) {
            result += '*';
            CQualifiers pointer_cv;
            while (i < tokens.size() && cv_word(tokens[i]))
                if (!pointer_cv.add(tokens[i++]))
                    return std::pmr::string(resource_ptr);
            pointer_cv.append(result);
        } else if ((token == "&" || token == "&&") && i == tokens.size()) {
            result += token;
        } else {
            return std::pmr::string(resource_ptr);
        }
    }
    return result;
}

} // namespace detail

/// Textual names are a separate, catalog-scoped service, not native identities.
/// Application-defined leaf names are supplied explicitly. Lookup never adds types.
class CTypeNames {
public:
    explicit CTypeNames(CTypeCatalog& catalog,
                        std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource())
        : m_catalog(catalog), m_pResource(resource_ptr), m_names(resource_ptr) {}

    template <class T> bool bind(std::string_view spelling) {
        const auto& descriptor = native_type<T>();
        if (descriptor.kind() != TypeKind::CLASS_TYPE &&
            descriptor.kind() != TypeKind::UNION_TYPE && descriptor.kind() != TypeKind::ENUMERATION)
            return false;
        auto name = detail::normalize_type_name(spelling, m_pResource);
        if (name.empty() || name.find_first_of(" *&") != std::pmr::string::npos)
            return false;
        for (const auto& entry : detail::FUNDAMENTAL_NAMES)
            if (entry.m_name == name)
                return false;
        for (const auto& entry : m_names)
            if (entry.m_id == descriptor.id() || entry.m_name == name)
                return entry.m_id == descriptor.id() && entry.m_name == name;
        m_catalog.registerType<T>();
        m_names.push_back({descriptor.id(), std::move(name)});
        return true;
    }

    [[nodiscard]] std::pmr::string canonicalName(const CNativeType& descriptor) const {
        if (const auto* component_ptr = descriptor.component()) {
            auto result = canonicalName(*component_ptr);
            if (result.empty())
                return result;
            switch (descriptor.kind()) {
            case TypeKind::POINTER:
                result += '*';
                break;
            case TypeKind::LVALUE_REFERENCE:
                result += '&';
                break;
            case TypeKind::RVALUE_REFERENCE:
                result += "&&";
                break;
            case TypeKind::QUALIFIED:
                detail::CQualifiers{descriptor.isConst(), descriptor.isVolatile()}.append(result);
                break;
            default:
                return std::pmr::string(m_pResource);
            }
            return result;
        }
        for (const auto& entry : detail::FUNDAMENTAL_NAMES)
            if (entry.m_id == descriptor.id())
                return std::pmr::string(entry.m_name, m_pResource);
        for (const auto& entry : m_names)
            if (entry.m_id == descriptor.id())
                return std::pmr::string(entry.m_name, m_pResource);
        return std::pmr::string(m_pResource);
    }

    [[nodiscard]] const CNativeType* find(std::string_view spelling) const {
        const auto normalized = detail::normalize_type_name(spelling, m_pResource);
        if (normalized.empty())
            return nullptr;
        for (const auto* descriptor_ptr : m_catalog.types())
            if (canonicalName(*descriptor_ptr) == normalized)
                return descriptor_ptr;
        return nullptr;
    }

private:
    struct CName {
        CTypeId m_id;
        std::pmr::string m_name;
    };

    CTypeCatalog& m_catalog;
    std::pmr::memory_resource* m_pResource;
    std::pmr::vector<CName> m_names;
};

} // namespace ilcpl
