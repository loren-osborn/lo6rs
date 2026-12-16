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

    struct CUninitialized {};
    CRuntimeValue(CUninitialized, TypePtr type) noexcept : m_pType(std::move(type)) {}

    static void check(const TypePtr& type) {
        if (!detail::valid_owned_value_layout(type))
            throw std::invalid_argument("unsupported runtime value type");
    }
    auto allocateStorage() const {
        // Retain raw storage until construction starts a native lifetime.
        // Destruction of an unconstructed value is never permitted, regardless
        // of whether the eventual failure is a result or a C++ exception.
        const auto size = m_pType->size();
        const auto alignment = m_pType->alignment();
        auto release_storage = [size, alignment](void* ptr) noexcept {
            memory::deallocate(ptr, size, alignment);
        };
        return std::unique_ptr<void, decltype(release_storage)>(memory::allocate(size, alignment),
                                                                release_storage);
    }
    template <class Construct> void initializeWith(Construct construct) {
        auto storage_ptr = allocateStorage();
        construct(storage_ptr.get());
        m_pStorage = storage_ptr.release();
    }
    template <class Construct>
    CType::OperationResult initializeWithImpl(const Construct& construct,
                                              CCallStackDebugContext& ctx) {
        if (!detail::valid_owned_value_layout(m_pType))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                   "unsupported runtime value layout"));
        auto storage_ptr = allocateStorage();
        auto status = construct(storage_ptr.get());
        if (status.encounteredError())
            return status;
        m_pStorage = storage_ptr.release();
        return std::monostate{};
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
    /// Create privately and publish only after the descriptor starts a lifetime.
    /// The descriptor must support native results; allocation exhaustion remains
    /// governed by the application provider contract.
    static CResult<CRuntimeValue> createImpl(TypePtr type, const memory::any& value,
                                             CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"construct runtime value"});
        CRuntimeValue next(CUninitialized{}, std::move(type));
        const auto status = next.initializeWithImpl(
            [&](void* ptr) { return next.m_pType->constructOwnedValueImpl(ptr, value, ctx); }, ctx);
        if (status.encounteredError())
            return CResult<CRuntimeValue>::propagateFailure(status);
        return next;
    }
    /// Construct the descriptor's semantic default (not a zeroed storage value).
    static CResult<CRuntimeValue> createDefaultImpl(TypePtr type, CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"construct runtime default"});
        CRuntimeValue next(CUninitialized{}, std::move(type));
        const auto status = next.initializeWithImpl(
            [&](void* ptr) { return next.m_pType->constructDefaultOwnedValueImpl(ptr, ctx); }, ctx);
        if (status.encounteredError())
            return CResult<CRuntimeValue>::propagateFailure(status);
        return next;
    }
    /// Copy an owned value using semantic snapshots, not raw byte copies.
    CResult<CRuntimeValue> copyImpl(CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"copy runtime value"});
        if (!m_pStorage)
            return CRuntimeValue(CUninitialized{}, m_pType);
        CRuntimeValue next(CUninitialized{}, m_pType);
        const auto status = next.initializeWithImpl(
            [&](void* ptr) { return m_pType->copyConstructOwnedValueImpl(ptr, m_pStorage, ctx); },
            ctx);
        if (status.encounteredError())
            return CResult<CRuntimeValue>::propagateFailure(status);
        return next;
    }
    CResult<const void*> addressImpl(CCallStackDebugContext& ctx) const {
        if (!m_pStorage)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "empty runtime value"));
        return static_cast<const void*>(m_pStorage);
    }
    CResult<memory::any> boxedImpl(CCallStackDebugContext& ctx) const {
        auto address = addressImpl(ctx);
        if (address.encounteredError())
            return CResult<memory::any>::propagateFailure(address);
        return m_pType->copyValueImpl(address.value(), ctx);
    }
    /// On failure the original lifetime, descriptor and value are unchanged.
    CType::OperationResult assignImpl(const memory::any& value, CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"replace runtime value"});
        if (!m_pStorage)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "empty runtime value"));
        auto next = createImpl(m_pType, value, ctx);
        if (next.encounteredError())
            return CType::OperationResult::propagateFailure(next);
        auto staged = detail::take_fresh_success(std::move(next));
        swap(staged);
        return std::monostate{};
    }
    CType::OperationResult resetImpl(CCallStackDebugContext& ctx) {
        if (!m_pStorage)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "empty runtime value"));
        auto next = createDefaultImpl(m_pType, ctx);
        if (next.encounteredError())
            return CType::OperationResult::propagateFailure(next);
        auto staged = detail::take_fresh_success(std::move(next));
        swap(staged);
        return std::monostate{};
    }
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
