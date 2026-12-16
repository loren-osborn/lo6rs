/** @file
 * @brief Fixed-size array descriptors and element-wise reconstruction.
 */
#pragma once
#include <lo6rs/reflection/collection_results.hpp>

namespace lo6rs {
template <class T, std::size_t N>
class CArrayType final
    : public CCapabilityType<CArrayType<T, N>, CNativeTypeBase<std::array<T, N>>> {
    TypedType<T> m_pElement;
    using Storage = std::array<T, N>;
    using Status = CType::OperationResult;

public:
    explicit CArrayType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ARRAY;
    }
    // Typed helpers also serve composite descriptors without boxing the array.
    Storage nativeDefaultValue() const {
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i)
            values.push_back(m_pElement->defaultValue());
        return nativeCompose(values);
    }
    memory::any defaultValue() const override {
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeDefaultValue();
        else {
            (void)nativeDefaultValue();
            throw std::logic_error("array elements cannot be copied");
        }
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        using Result = CResult<memory::any>;
        if constexpr (detail::CResultNativeStorage<Storage>::value) {
            if (supportsResultValueOperations()) {
                std::vector<T> values;
                values.reserve(N);
                for (std::size_t i = 0; i < N; ++i) {
                    CCallStackDebugContext::CFrame frame(
                        ctx, {"default array element " + std::to_string(i)});
                    auto value = m_pElement->defaultValueImpl(ctx);
                    if (value.encounteredError())
                        return Result::propagateFailure(value);
                    auto boxed = detail::take_fresh_success(std::move(value));
                    auto* value_ptr = memory::any_cast<T>(&boxed);
                    if (!value_ptr)
                        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                               "wrong boxed array default"));
                    const auto valid = m_pElement->validateImpl(value_ptr, ctx);
                    if (valid.encounteredError())
                        return Result::propagateFailure(valid);
                    values.emplace_back(std::move(*value_ptr));
                }
                return [&]<std::size_t... I>(std::index_sequence<I...>) -> Result {
                    return memory::any(Storage{std::move(values[I])...});
                }(std::make_index_sequence<N>{});
            }
        }
        return CType::defaultValueImpl(ctx);
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CArrayType>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    CResult<std::size_t> capElementCountImpl(const void* ptr, CCallStackDebugContext& ctx) const {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null collection storage"));
        return std::size_t(N);
    }
    CResult<const void*> capElementAddressImpl(const void* ptr, std::size_t index,
                                               CCallStackDebugContext& ctx) const {
        const auto count = capElementCountImpl(ptr, ctx);
        if (count.encounteredError())
            return CResult<const void*>::propagateFailure(count);
        if (index >= count.value())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "collection index out of range"));
        return std::addressof((*static_cast<const Storage*>(ptr))[index]);
    }
    CResult<void*> capElementAddressImpl(void* ptr, std::size_t index,
                                         CCallStackDebugContext& ctx) const {
        const auto count = capElementCountImpl(ptr, ctx);
        if (count.encounteredError())
            return CResult<void*>::propagateFailure(count);
        if (index >= count.value())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "collection index out of range"));
        return std::addressof((*static_cast<Storage*>(ptr))[index]);
    }
    CResult<std::vector<memory::any>> capElementsImpl(const memory::any& boxed,
                                                      CCallStackDebugContext& ctx) const {
        return detail::collection_elements_impl<Storage>(*this, boxed, ctx);
    }
    CResult<memory::any> capComposeImpl(const std::vector<memory::any>& values,
                                        CCallStackDebugContext& ctx) const {
        using Result = CResult<memory::any>;
        if constexpr (std::is_copy_constructible_v<T>) {
            if (values.size() != N)
                LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "array size mismatch"));
            std::vector<T> staged;
            staged.reserve(N);
            for (std::size_t i = 0; i < N; ++i) {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"compose array element " + std::to_string(i)});
                auto value = detail::copy_collection_element_impl<T>(*m_pElement, values[i], ctx);
                if (value.encounteredError())
                    return Result::propagateFailure(value);
                staged.emplace_back(detail::take_fresh_success(std::move(value)));
            }
            return [&]<std::size_t... I>(std::index_sequence<I...>) -> Result {
                return memory::any(Storage{std::move(staged[I])...});
            }(std::make_index_sequence<N>{});
        } else
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "collection elements cannot be copied"));
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    Storage nativeCompose(const std::vector<memory::any>& values) const {
        if (values.size() != N)
            throw std::invalid_argument("array size mismatch");
        if constexpr (std::is_copy_constructible_v<T>) {
            auto make = [&]<std::size_t... I>(std::index_sequence<I...>) {
                return Storage{memory::any_cast<const T&>(values[I])...};
            };
            auto result = make(std::make_index_sequence<N>{});
            validate(&result);
            return result;
        } else
            throw std::logic_error("array elements cannot be copied");
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeCompose(values);
        else {
            (void)nativeCompose(values);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    std::optional<std::size_t> capFixedExtent() const noexcept {
        return N;
    }
    std::size_t capElementCount(const void*) const {
        return N;
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        return &static_cast<const std::array<T, N>*>(ptr)->at(i);
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        return &static_cast<std::array<T, N>*>(ptr)->at(i);
    }
    // Prevalidate every element before a no-fail native commit. Descriptors
    // with custom replacement hooks (including allocator-sensitive elements)
    // retain their per-element legacy transaction until that contract migrates.
    bool supportsResultValueOperations() const noexcept override {
        return detail::CResultNativeStorage<Storage>::value &&
               m_pElement->supportsResultValueOperations() &&
               m_pElement->supportsDirectNativeAssignment();
    }
    bool supportsDirectNativeAssignment() const noexcept override {
        return supportsResultValueOperations();
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        return supportsResultValueOperations() &&
               serialization::detail::has_result_sequence(f, c) &&
               m_pElement->supportsResultIO(f, c);
    }
    Status validateImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !ptr)
            return CNativeTypeBase<Storage>::validateImpl(ptr, ctx);
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::validate_reflected_items(
            *m_pElement, N, [&](std::size_t i) { return std::addressof(values[i]); }, ctx, false);
    }
    Status requireReadReplacementImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !ptr)
            return CNativeTypeBase<Storage>::requireReadReplacementImpl(ptr, ctx);
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::validate_reflected_items(
            *m_pElement, N, [&](std::size_t i) { return std::addressof(values[i]); }, ctx, true);
    }
    Status writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::write_reflected_items(
            out, *m_pElement, N, [&](std::size_t i) { return std::addressof(values[i]); }, f, c,
            ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<Storage>::value) {
            if (supportsResultIO(f, c)) {
                if (N > c.limits().m_maxCollection)
                    LO6RS_FAIL(ctx, CError("array size mismatch"));
                std::array<std::optional<T>, N> values;
                std::size_t count = 0;
                const auto status = detail::read_reflected_items<T>(
                    in, *m_pElement, N, f, c, ctx, [](std::size_t hint) { return hint <= N; },
                    [&](T&& value) {
                        if (count == N)
                            return false;
                        values[count++].emplace(std::move(value));
                        return true;
                    });
                if (status.encounteredError())
                    return CResult<memory::any>::propagateFailure(status);
                if (count != N)
                    LO6RS_FAIL(ctx, CError("array size mismatch"));
                auto compose = [&]<std::size_t... I>(std::index_sequence<I...>) {
                    return Storage{std::move(*values[I])...};
                };
                auto next = compose(std::make_index_sequence<N>{});
                const auto valid = validateImpl(&next, ctx);
                if (valid.encounteredError())
                    return CResult<memory::any>::propagateFailure(valid);
                return memory::any(std::move(next));
            }
        }
        return CType::readDefaultImpl(in, f, c, ctx);
    }
    CResult<memory::any> readValueImpl(std::istream& in, const void* ptr,
                                       const serialization::CFormat& f,
                                       const serialization::CContext& c,
                                       CCallStackDebugContext& ctx) const override {
        if (ptr)
            return CType::readValueImpl(in, ptr, f, c, ctx);
        return readDefaultImpl(in, f, c, ctx);
    }
    void requireReadReplacement(const void* ptr) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(requireReadReplacementImpl(ptr, ctx));
            return;
        }
        for (const auto& value : *static_cast<const Storage*>(ptr))
            m_pElement->requireReadReplacement(&value);
    }
    void validate(const void* ptr) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(validateImpl(ptr, ctx));
            return;
        }
        for (auto& x : *static_cast<const std::array<T, N>*>(ptr))
            m_pElement->validate(&x);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        auto child = c.sequenceElement();
        validate(ptr);
        if (N > c.limits().m_maxCollection)
            throw serialization::CLegacyException("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, N, c);
        std::size_t index = 0;
        for (auto& x : *static_cast<const std::array<T, N>*>(ptr)) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            m_pElement->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    Storage nativeReadDefault(std::istream& s, const serialization::CFormat& f,
                              const serialization::CContext& c) const {
        auto child = c.sequenceElement();
        if (N > c.limits().m_maxCollection)
            throw serialization::CLegacyException("array size mismatch");
        auto sequence = serialization::detail::sequence_reader(s, f, N, c);
        std::vector<memory::any> values;
        values.reserve(N);
        for (std::size_t i = 0; i < N; ++i) {
            if (!sequence.next())
                throw serialization::CLegacyException("array size mismatch");
            sequence.beginItem();
            values.push_back(m_pElement->readDefault(s, f, child));
            sequence.item();
        }
        sequence.finish();
        return nativeCompose(values);
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(readDefaultImpl(s, f, c, ctx));
        }
        if constexpr (std::is_copy_constructible_v<T>)
            return nativeReadDefault(s, f, c);
        else {
            (void)nativeReadDefault(s, f, c);
            throw std::logic_error("array elements cannot be copied");
        }
    }
    memory::any readValue(std::istream& s, const void* current_ptr, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(s, f, c);
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->restoreValueImpl(ptr, value, ctx));
            return;
        }
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        for (std::size_t i = 0; i < N; ++i)
            m_pElement->restoreNativeValue(capElementAddress(ptr, i), &next[i]);
    }
    void assignValue(void* ptr, const memory::any& value) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->assignValueImpl(ptr, value, ctx));
            return;
        }
        auto& next = memory::any_cast<const std::array<T, N>&>(value);
        validate(&next);
        auto before = this->copyValue(ptr);
        try {
            for (std::size_t i = 0; i < N; ++i)
                m_pElement->assignNativeValue(capElementAddress(ptr, i), &next[i]);
        } catch (...) {
            restoreValue(ptr, before);
            throw;
        }
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->readImpl(s, ptr, f, c, ctx));
            return;
        }
        requireReadReplacement(ptr);
        auto value = readDefault(s, f, c);
        assignValue(ptr, value);
    }
};
template <class T, std::size_t N> TypedType<std::array<T, N>> array_type(TypedType<T> e) {
    return make_type<CArrayType<T, N>>(std::move(e));
}
} // namespace lo6rs
