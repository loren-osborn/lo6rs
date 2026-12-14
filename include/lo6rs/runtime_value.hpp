/** @file
 * @brief Independently allocated native values with type-directed lifetime management.
 */
#pragma once
#include <lo6rs/reflection/type.hpp>

namespace lo6rs {
/// Own one actual native value with its descriptor, alignment and lifetime.
/// This is not a member of the reflected CObject and has no member offset.
/// Exposed addresses are borrowed until assignment, move or destruction.
class CRuntimeValue {
    TypePtr m_pType;
    void* m_pStorage = nullptr;

    static void check(const TypePtr& type) {
        if (!detail::valid_owned_value_layout(type))
            throw std::invalid_argument("unsupported runtime value type");
    }
    template <class Construct> void initializeWith(Construct construct) {
        // Retain raw storage until construction starts a native lifetime.
        // Destruction of an unconstructed value is never permitted, regardless
        // of whether the eventual failure is a result or a C++ exception.
        const auto size = m_pType->size();
        const auto alignment = m_pType->alignment();
        auto release_storage = [size, alignment](void* ptr) noexcept {
            memory::deallocate(ptr, size, alignment);
        };
        std::unique_ptr<void, decltype(release_storage)> storage_ptr(
            memory::allocate(size, alignment), release_storage);
        construct(storage_ptr.get());
        m_pStorage = storage_ptr.release();
    }
    void initialize(const memory::any& value) {
        initializeWith([&](void* ptr) { m_pType->constructOwnedValue(ptr, value); });
    }
    void clear() noexcept {
        if (m_pStorage) {
            m_pType->destroyOwnedValue(m_pStorage);
            memory::deallocate(m_pStorage, m_pType->size(), m_pType->alignment());
        }
    }

public:
    explicit CRuntimeValue(TypePtr type_ptr) : m_pType(std::move(type_ptr)) {
        check(m_pType);
        initializeWith([&](void* ptr) { m_pType->constructDefaultOwnedValue(ptr); });
    }
    CRuntimeValue(TypePtr type_ptr, const memory::any& value) : m_pType(std::move(type_ptr)) {
        check(m_pType);
        initialize(value);
    }
    CRuntimeValue(const CRuntimeValue& other) : m_pType(other.m_pType) {
        if (other)
            initializeWith(
                [&](void* ptr) { m_pType->copyConstructOwnedValue(ptr, other.address()); });
    }
    CRuntimeValue(CRuntimeValue&& other) noexcept
        : m_pType(std::move(other.m_pType)), m_pStorage(std::exchange(other.m_pStorage, nullptr)) {}
    ~CRuntimeValue() {
        clear();
    }
    void swap(CRuntimeValue& other) noexcept {
        m_pType.swap(other.m_pType);
        std::swap(m_pStorage, other.m_pStorage);
    }
    CRuntimeValue& operator=(const CRuntimeValue& other) {
        if (this != &other) {
            CRuntimeValue next(other);
            swap(next);
        }
        return *this;
    }
    CRuntimeValue& operator=(CRuntimeValue&& other) noexcept {
        if (this != &other) {
            CRuntimeValue next(std::move(other));
            swap(next);
        }
        return *this;
    }
    explicit operator bool() const noexcept {
        return m_pStorage != nullptr;
    }
    const CType& type() const {
        if (!m_pStorage)
            throw std::logic_error("empty runtime value");
        return *m_pType;
    }
    TypePtr descriptor() const noexcept {
        return m_pType;
    }
    const void* address() const {
        (void)type();
        return m_pStorage;
    }
    memory::any boxed() const {
        return type().copyValue(address());
    }
    template <class T> const T& get() const {
        if (type().nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
            throw std::invalid_argument("runtime value native type mismatch");
        return *static_cast<const T*>(address());
    }
    void assign(const memory::any& value) {
        (void)type();
        CRuntimeValue next(m_pType, value);
        swap(next);
    }
    void reset() {
        (void)type();
        CRuntimeValue next(m_pType);
        swap(next);
    }
};
} // namespace lo6rs
