/** @file
 * @brief Persistent class identities without a dependency on complete metadata.
 */
#pragma once
#include <cstddef>
#include <functional>
#include <memory>
#include <variant>

namespace lo6rs {
class CClassInfo;
using ClassAccessor = const CClassInfo& (*)();
/// An identity binding, not a snapshot of a normal class's descriptor address.
/// Runtime definitions without a static accessor retain their existing ownership
/// contract. An asset-local definition carries its shared owner when available.
class CClassReference {
    std::variant<ClassAccessor, const CClassInfo*, std::shared_ptr<const CClassInfo>> m_value;

public:
    CClassReference() noexcept : m_value(static_cast<const CClassInfo*>(nullptr)) {}
    explicit CClassReference(ClassAccessor accessor) noexcept : m_value(accessor) {}
    explicit CClassReference(const CClassInfo* ptr);
    ClassAccessor accessor() const noexcept {
        if (auto ptr = std::get_if<ClassAccessor>(&m_value))
            return *ptr;
        return nullptr;
    }
    /// Test presence without invoking an accessor or requiring complete metadata.
    bool hasBinding() const noexcept {
        if (auto ptr = std::get_if<ClassAccessor>(&m_value))
            return *ptr != nullptr;
        if (auto ptr = std::get_if<std::shared_ptr<const CClassInfo>>(&m_value))
            return bool(*ptr);
        return std::get<const CClassInfo*>(m_value) != nullptr;
    }
    const CClassInfo* get() const {
        if (auto fn_ptr = std::get_if<ClassAccessor>(&m_value))
            return *fn_ptr ? &(*fn_ptr)() : nullptr;
        if (auto owner_ptr = std::get_if<std::shared_ptr<const CClassInfo>>(&m_value))
            return owner_ptr->get();
        return std::get<const CClassInfo*>(m_value);
    }
    bool operator==(const CClassReference& rhs) const {
        return get() == rhs.get();
    }
};
/// Compare published identities without storing resolved native addresses.
struct CClassReferenceLess {
    using is_transparent = void;
    bool operator()(const CClassReference& left, const CClassReference& right) const {
        return std::less<const CClassInfo*>{}(left.get(), right.get());
    }
    bool operator()(const CClassReference& left, const CClassInfo* right) const {
        return std::less<const CClassInfo*>{}(left.get(), right);
    }
    bool operator()(const CClassInfo* left, const CClassReference& right) const {
        return std::less<const CClassInfo*>{}(left, right.get());
    }
};
struct CClassReferenceHash {
    std::size_t operator()(const CClassReference& value) const {
        return std::hash<const CClassInfo*>{}(value.get());
    }
};
} // namespace lo6rs
