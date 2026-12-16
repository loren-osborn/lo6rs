/** @file
 * @brief Native object identity, lifetime, and retained dynamic/opaque state.
 */
#pragma once
#include <lo6rs/config.hpp>
#include <lo6rs/result_fwd.hpp>
#include <cassert>
#include <concepts>
#include <iosfwd>
#include <type_traits>
#if LO6RS_HAS_RTTI
#include <typeinfo>
#endif
#include <span>
#include <utility>
#include <lo6rs/event_listener.hpp>
#include <lo6rs/formats/opaque_data.hpp>
#include <variant> // std::monostate for result-returning edits

namespace lo6rs {
namespace serialization {
struct CContext;
class CPreparedSerializationPlan;
class CSerializationRegistry;
namespace detail {
class CUnknownPopulationBuilder;
} // namespace detail
} // namespace serialization
class CObject;
class CCallStackDebugContext;
class CDynamicPropertyBag;
struct CDynamicProperty;
namespace detail {
struct CSelfReflectionBuilder;
struct CObjectCastAccess;
class CRuntimePropertyAccess;
// Only native reflected classes have this identity. No registration, allocation,
// descriptor construction, names or ILCPL callable identity is involved.
template <class T> inline constinit unsigned char g_nativeClassToken{};
class CNativeClassId {
    const unsigned char* m_pToken;
    explicit constexpr CNativeClassId(const unsigned char* token_ptr) noexcept
        : m_pToken(token_ptr) {}
    template <class T> friend constexpr CNativeClassId native_class_id() noexcept;

public:
    constexpr bool operator==(const CNativeClassId&) const noexcept = default;
};
template <class T> constexpr CNativeClassId native_class_id() noexcept {
    static_assert(std::derived_from<T, CObject>);
    return CNativeClassId(&g_nativeClassToken<T>);
}
// The optional property bag has a type-directed lifetime, but CObject itself
// must be complete before CType. Only the allocated bag needs this vtable.
class CDynamicStorage {
public:
    virtual ~CDynamicStorage() = default;
    virtual std::unique_ptr<CDynamicStorage> clone() const = 0;
};
} // namespace detail
/** Native object base. Copy construction establishes a distinct identity;
 * assignment preserves the destination identity and shared ownership block.
 */
class CObject : public std::enable_shared_from_this<CObject>,
                public memory::CAllocated,
                public CEventListener {
    friend struct detail::CObjectCastAccess;
    friend class CObjectView;
    friend class CClassInfo;
    // Declared before the owned values so their descriptors remain valid
    // through destruction. Native instances leave this empty.
    std::shared_ptr<const CClassInfo> m_pContextClass;
    friend class serialization::detail::CUnknownPopulationBuilder;
    mutable std::shared_ptr<int> m_pLife;
    std::unique_ptr<serialization::CGenericData> m_pGeneric;
    std::unique_ptr<detail::CDynamicStorage> m_pDynamic;
    bool m_bDefinitionObject = false;
    CResult<std::monostate> editGenericPropertyImpl(std::string_view key,
                                                    serialization::CGenericValue value,
                                                    CCallStackDebugContext& context);
    std::weak_ptr<int> lifetime() const {
        if (!m_pLife)
            m_pLife = memory::make_shared<int>(0);
        return m_pLife;
    }

protected:
    /// Native subobject query, independent of the effective reflected class.
    /// Implementations may expose only actual, accessible C++ subobjects.
    virtual const void* nativeAddress(detail::CNativeClassId type) const noexcept {
        return type == detail::native_class_id<CObject>() ? this : nullptr;
    }
    // Exact declared identity is distinct from a successful ancestry query.
    // Undeclared native subclasses inherit this identity; RTTI can diagnose
    // that contract violation when available without requiring it.
    virtual detail::CNativeClassId nativeExactClass() const noexcept {
        return detail::native_class_id<CObject>();
    }
    virtual const detail::CRuntimePropertyAccess* runtimePropertyAccess() const noexcept {
        return nullptr;
    }
    enum class ReflectionAccess { DEFINITION };
    explicit CObject(ReflectionAccess) noexcept : m_bDefinitionObject(true) {}
    void retainContextClass(std::shared_ptr<const CClassInfo> owner_ptr) noexcept {
        m_pContextClass = std::move(owner_ptr);
    }

public:
    using Lo6rsNativeCastSelf = CObject;
    CObject() = default;
    bool definitionObject() const noexcept {
        return m_bDefinitionObject;
    }
    CObject(const CObject& other)
        : std::enable_shared_from_this<CObject>(), m_pContextClass(other.m_pContextClass),
          m_pGeneric(other.m_pGeneric ? other.m_pGeneric->clone() : nullptr),
          m_pDynamic(other.m_pDynamic ? other.m_pDynamic->clone() : nullptr),
          m_bDefinitionObject(other.m_bDefinitionObject) {}
    CObject(CObject&& other) noexcept
        : m_pContextClass(other.m_pContextClass), m_pGeneric(std::move(other.m_pGeneric)),
          m_pDynamic(std::move(other.m_pDynamic)), m_bDefinitionObject(other.m_bDefinitionObject) {}
    CObject& operator=(const CObject& other) {
        if (this != &other) {
            auto next_generic_ptr = other.m_pGeneric ? other.m_pGeneric->clone() : nullptr;
            auto next_dynamic_ptr = other.m_pDynamic ? other.m_pDynamic->clone() : nullptr;
            m_pGeneric = std::move(next_generic_ptr);
            m_pDynamic = std::move(next_dynamic_ptr);
        }
        return *this;
    }
    CObject& operator=(CObject&& other) noexcept {
        if (this != &other) {
            m_pGeneric = std::move(other.m_pGeneric);
            m_pDynamic = std::move(other.m_pDynamic);
        }
        return *this;
    }
    std::span<const CDynamicProperty> dynamicProperties() const noexcept;
    const CDynamicProperty& dynamicProperty(std::string_view key) const;
    CResult<CDynamicPropertyBag> dynamicSnapshotImpl(CCallStackDebugContext&) const;
    CResult<const CDynamicProperty*> dynamicPropertyImpl(std::string_view,
                                                         CCallStackDebugContext&) const;
    CResult<std::monostate> setDynamicPropertiesImpl(CDynamicPropertyBag, CCallStackDebugContext&);
    CResult<std::monostate> addDynamicPropertyImpl(std::string_view, std::string_view,
                                                   const memory::any&, CCallStackDebugContext&);
    CResult<std::monostate> setDynamicPropertyImpl(std::string_view, const memory::any&,
                                                   CCallStackDebugContext&);
    CResult<std::monostate> eraseDynamicPropertyImpl(std::string_view, CCallStackDebugContext&);
    CResult<std::monostate> renameDynamicPropertyImpl(std::string_view, std::string_view,
                                                      CCallStackDebugContext&);
    CDynamicPropertyBag dynamicSnapshot() const;
    std::unique_ptr<CDynamicPropertyBag> copyDynamicData() const;
    void replaceDynamicData(std::unique_ptr<CDynamicPropertyBag> data_ptr) noexcept;
    void setDynamicProperties(CDynamicPropertyBag next);
    void addDynamicProperty(std::string_view key, std::string_view tag, const memory::any& value);
    void setDynamicProperty(std::string_view key, const memory::any& value);
    void eraseDynamicProperty(std::string_view key);
    void renameDynamicProperty(std::string_view key, std::string_view replacement);
    const serialization::CGenericData* genericData() const noexcept {
        return m_pGeneric.get();
    }
    const memory::Vector<serialization::CGenericProperty>& genericProperties() const noexcept {
        static const memory::Vector<serialization::CGenericProperty> empty;
        return m_pGeneric ? m_pGeneric->m_properties : empty;
    }
    void replaceGenericData(std::unique_ptr<serialization::CGenericData> data_ptr) noexcept {
        m_pGeneric = std::move(data_ptr);
    }
    /// Checked raw opaque-field edit. Include reflection/generic_properties.hpp
    /// (or reflection/object.hpp) for the result and legacy editing definitions.
    [[nodiscard]] CValueOrError<std::monostate>
    tryEditGenericProperty(std::string_view key, serialization::CGenericValue value);
    /// Restore a trusted complete field snapshot, including promoted interpretation.
    CResult<std::monostate> replaceGenericPropertyImpl(serialization::CGenericProperty value,
                                                       CCallStackDebugContext& context);
    [[nodiscard]] CValueOrError<std::monostate>
    tryReplaceGenericProperty(serialization::CGenericProperty value);
#if LO6RS_ENABLE_EXCEPTIONS
    /// @throwingoptin
    void editGenericProperty(std::string_view key, serialization::CGenericValue value);
    /// @throwingoptin
    void replaceGenericProperty(serialization::CGenericProperty value);
#endif
    /// Select a prepared plan for a named request when no application class
    /// override applies, before any I/O. Return null
    /// to reject the mode. Inherit this policy or override it in a derived class.
    virtual std::shared_ptr<const serialization::CPreparedSerializationPlan> selectSerialization(
        unsigned int, const serialization::CSerializationRegistry&,
        std::shared_ptr<const serialization::CPreparedSerializationPlan> plan_ptr) const {
        return plan_ptr;
    }
    /// Encode a direct object using named dispatch. Include serialization/modes.hpp.
    std::string serialize(unsigned int mode, const serialization::CSerializationRegistry& registry,
                          const serialization::CContext& context) const;
    std::string serialize(unsigned int mode,
                          const serialization::CSerializationRegistry& registry) const;
    std::string serialize(unsigned int mode) const;
    /// Restore this existing object from an explicitly bounded direct-object payload.
    void deserialize(std::istream& in, std::size_t size, unsigned int mode,
                     const serialization::CSerializationRegistry& registry,
                     const serialization::CContext& context);
    void deserialize(std::istream& in, std::size_t size, unsigned int mode,
                     const serialization::CSerializationRegistry& registry);
    void deserialize(std::istream& in, std::size_t size, unsigned int mode);
    virtual bool handleUnknownProperty(std::string_view, const serialization::CGenericValue&) {
        return false;
    }
    virtual ~CObject() {
        m_pLife.reset();
    }
    virtual const CClassInfo& GetClassInfo() const = 0;
    static const CClassInfo& GetStaticClassInfo();
    static std::unique_ptr<CObject> lo6rsMakeUnknown();
};
namespace detail {
struct CObjectCastAccess {
    template <class T> static const T* get(const CObject* ptr) noexcept {
        static_assert(std::derived_from<std::remove_const_t<T>, CObject>);
        auto* result_ptr = ptr ? static_cast<const T*>(
                                     ptr->nativeAddress(native_class_id<std::remove_const_t<T>>()))
                               : nullptr;
#if LO6RS_VERIFY_NATIVE_CASTS && !defined(NDEBUG)
        // A null query can be intentional (undeclared subclass or unlisted
        // native branch); every successful declared query must agree with RTTI.
        assert(!result_ptr || result_ptr == dynamic_cast<const T*>(ptr));
#endif
        return result_ptr;
    }
    static CNativeClassId exactClass(const CObject& object) noexcept {
        return object.nativeExactClass();
    }
    static const CRuntimePropertyAccess* runtimeProperties(const CObject& object) noexcept {
        return object.runtimePropertyAccess();
    }
    static CRuntimePropertyAccess* runtimeProperties(CObject& object) noexcept {
        return const_cast<CRuntimePropertyAccess*>(std::as_const(object).runtimePropertyAccess());
    }
    template <class T> static T* get(CObject* ptr) noexcept {
        return const_cast<T*>(get<T>(static_cast<const CObject*>(ptr)));
    }
};
} // namespace detail

/// Query the declared native inheritance chain, without consulting GetClassInfo().
/// Null or incompatible pointers return null. A const source stays const.
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
const T* object_cast(const CObject* ptr) noexcept {
    return detail::CObjectCastAccess::get<T>(ptr);
}
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
T* object_cast(CObject* ptr) noexcept {
    return detail::CObjectCastAccess::get<T>(ptr);
}
template <class T>
    requires std::derived_from<std::remove_const_t<T>, CObject> && (!std::is_volatile_v<T>)
T* object_cast(std::nullptr_t) noexcept {
    return nullptr;
}
/// Alias the existing ownership block on success. Failure (including a null
/// alias) returns an empty owner; no ownership is manufactured from an address.
template <class T, class S>
    requires std::derived_from<std::remove_const_t<T>, CObject> &&
             std::derived_from<std::remove_const_t<S>, CObject> &&
             (!std::is_volatile_v<T> && !std::is_volatile_v<S>)
auto shared_object_cast(const std::shared_ptr<S>& owner_ptr) noexcept
    -> std::shared_ptr<std::conditional_t<std::is_const_v<S>, const T, T>> {
    using Result = std::conditional_t<std::is_const_v<S>, const T, T>;
    if (auto* ptr = object_cast<T>(owner_ptr.get()))
        return std::shared_ptr<Result>(owner_ptr, ptr);
    return {};
}
namespace detail {
// An inherited declaration covers only its named base, not the subclass.
template <class T>
concept DeclaredNativeCast = requires {
    typename T::Lo6rsNativeCastSelf;
    requires std::same_as<typename T::Lo6rsNativeCastSelf, T>;
};
/// Exact inline values require a declared concrete native identity, not just
/// a compatible ancestor. An undeclared derived object seen via its base
/// reference is indistinguishable without RTTI; check it when available.
template <class T>
    requires DeclaredNativeCast<T> && std::derived_from<T, CObject>
[[nodiscard]] bool has_exact_native_class(const CObject& object) noexcept {
    if (CObjectCastAccess::exactClass(object) != native_class_id<T>())
        return false;
#if LO6RS_HAS_RTTI
    if (typeid(object) != typeid(T))
        return false;
#endif
    return true;
}
} // namespace detail
} // namespace lo6rs

/// Opt in to native casting for a manually defined class. Ordinary
/// LO6RS_DECLARE_CLASS variants already emit this override. PARENT must be
/// the actual accessible native reflected base, not a compatibility descriptor.
#define LO6RS_DECLARE_NATIVE_CAST(CLASS, PARENT)                                                   \
    const void* nativeAddress(::lo6rs::detail::CNativeClassId type) const noexcept override {      \
        static_assert(::std::same_as<::std::remove_cvref_t<decltype(*this)>, CLASS>);              \
        static_assert(::std::derived_from<CLASS, PARENT> && !::std::same_as<CLASS, PARENT>);       \
        if (type == ::lo6rs::detail::native_class_id<CLASS>())                                     \
            return this;                                                                           \
        return PARENT::nativeAddress(type);                                                        \
    }                                                                                              \
    ::lo6rs::detail::CNativeClassId nativeExactClass() const noexcept override {                   \
        return ::lo6rs::detail::native_class_id<CLASS>();                                          \
    }                                                                                              \
    using Lo6rsNativeCastSelf = CLASS
