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
    TypePtr type_;
    void* storage_ = nullptr;

    static void check(const TypePtr& type) {
        if (!detail::valid_owned_value_layout(type))
            throw std::invalid_argument("unsupported runtime value type");
    }
    template <class Construct> void initialize_with(Construct construct) {
        storage_ = memory::allocate(type_->size(), type_->alignment());
        try {
            construct(storage_);
        } catch (...) {
            memory::deallocate(storage_, type_->size(), type_->alignment());
            storage_ = nullptr;
            throw;
        }
    }
    void initialize(const memory::any& value) {
        initialize_with([&](void* p) { type_->construct_owned_value(p, value); });
    }
    void clear() noexcept {
        if (storage_) {
            type_->destroy_owned_value(storage_);
            memory::deallocate(storage_, type_->size(), type_->alignment());
        }
    }

public:
    explicit CRuntimeValue(TypePtr type) : type_(std::move(type)) {
        check(type_);
        initialize_with([&](void* p) { type_->construct_default_owned_value(p); });
    }
    CRuntimeValue(TypePtr type, const memory::any& value) : type_(std::move(type)) {
        check(type_);
        initialize(value);
    }
    CRuntimeValue(const CRuntimeValue& other) : type_(other.type_) {
        if (other)
            initialize_with(
                [&](void* p) { type_->copy_construct_owned_value(p, other.address()); });
    }
    CRuntimeValue(CRuntimeValue&& other) noexcept
        : type_(std::move(other.type_)), storage_(std::exchange(other.storage_, nullptr)) {}
    ~CRuntimeValue() {
        clear();
    }
    void swap(CRuntimeValue& other) noexcept {
        type_.swap(other.type_);
        std::swap(storage_, other.storage_);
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
        return storage_ != nullptr;
    }
    const CType& type() const {
        if (!storage_)
            throw std::logic_error("empty runtime value");
        return *type_;
    }
    TypePtr descriptor() const noexcept {
        return type_;
    }
    const void* address() const {
        (void)type();
        return storage_;
    }
    memory::any boxed() const {
        return type().copy_value(address());
    }
    template <class T> const T& get() const {
        if (type().native_type() != typeid(T))
            throw std::invalid_argument("runtime value native type mismatch");
        return *static_cast<const T*>(address());
    }
    void assign(const memory::any& value) {
        (void)type();
        CRuntimeValue next(type_, value);
        swap(next);
    }
    void reset() {
        (void)type();
        CRuntimeValue next(type_);
        swap(next);
    }
};
} // namespace lo6rs
