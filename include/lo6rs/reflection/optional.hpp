/** @file
 * @brief Optional native values and compositional reconstruction.
 */
#pragma once
#include <lo6rs/reflection/collection_results.hpp>

namespace lo6rs {
template <class T>
class COptionalType final
    : public CCapabilityType<COptionalType<T>, CNativeTypeBase<std::optional<T>>> {
    TypedType<T> m_pElement;
    using Value = std::optional<T>;
    using Status = CType::OperationResult;

public:
    explicit COptionalType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null optional element type");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::OPTIONAL;
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool capNullable() const noexcept {
        return true;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const COptionalType>(&rhs);
        return p && m_pElement->equals(*p->m_pElement);
    }
    CResult<std::size_t> capElementCountImpl(const void* ptr, CCallStackDebugContext& ctx) const {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null collection storage"));
        return std::size_t(static_cast<const Value*>(ptr)->has_value() ? 1u : 0u);
    }
    CResult<const void*> capElementAddressImpl(const void* ptr, std::size_t index,
                                               CCallStackDebugContext& ctx) const {
        const auto count = capElementCountImpl(ptr, ctx);
        if (count.encounteredError())
            return CResult<const void*>::propagateFailure(count);
        if (index >= count.value())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "collection index out of range"));
        return std::addressof(**static_cast<const Value*>(ptr));
    }
    CResult<void*> capElementAddressImpl(void* ptr, std::size_t index,
                                         CCallStackDebugContext& ctx) const {
        const auto count = capElementCountImpl(ptr, ctx);
        if (count.encounteredError())
            return CResult<void*>::propagateFailure(count);
        if (index >= count.value())
            LO6RS_FAIL(
                ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "collection index out of range"));
        return std::addressof(**static_cast<Value*>(ptr));
    }
    CResult<std::vector<memory::any>> capElementsImpl(const memory::any& boxed,
                                                      CCallStackDebugContext& ctx) const {
        return detail::collection_elements_impl<Value>(*this, boxed, ctx);
    }
    CResult<memory::any> capComposeImpl(const std::vector<memory::any>& values,
                                        CCallStackDebugContext& ctx) const {
        using Result = CResult<memory::any>;
        if constexpr (std::is_copy_constructible_v<T>) {
            if (values.size() > 1)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "optional size mismatch"));
            if (values.empty())
                return memory::any(Value{});
            auto value = detail::copy_collection_element_impl<T>(*m_pElement, values.front(), ctx);
            if (value.encounteredError())
                return Result::propagateFailure(value);
            return memory::any(Value{detail::take_fresh_success(std::move(value))});
        } else
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "collection elements cannot be copied"));
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        using Storage = std::optional<T>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        using Storage = std::optional<T>;
        if (values.size() > 1)
            throw std::invalid_argument("optional size mismatch");
        if (values.empty())
            return Storage{};
        auto& v = memory::any_cast<const T&>(values.front());
        m_pElement->validate(&v);
        return Storage{v};
    }
    std::size_t capElementCount(const void* ptr) const {
        return static_cast<const Value*>(ptr)->has_value() ? 1 : 0;
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<const Value*>(ptr)->value();
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        if (i)
            throw std::out_of_range("optional index");
        return &static_cast<Value*>(ptr)->value();
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<Value>::value) {
            if (supportsResultValueOperations()) {
                return memory::any(Value{});
            }
        }
        return CType::defaultValueImpl(ctx);
    }
    bool supportsResultValueOperations() const noexcept override {
        return detail::CResultNativeStorage<Value>::value &&
               m_pElement->supportsResultValueOperations();
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        return supportsResultValueOperations() &&
               serialization::detail::has_result_sequence(f, c) &&
               m_pElement->supportsResultIO(f, c);
    }
    Status validateImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !ptr)
            return CNativeTypeBase<Value>::validateImpl(ptr, ctx);
        const auto& value = *static_cast<const Value*>(ptr);
        if (value)
            return detail::validate_reflected_items(
                *m_pElement, 1, [&](std::size_t) { return std::addressof(*value); }, ctx, false);
        return std::monostate{};
    }
    Status requireReadReplacementImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !ptr)
            return CNativeTypeBase<Value>::requireReadReplacementImpl(ptr, ctx);
        const auto& value = *static_cast<const Value*>(ptr);
        if (value)
            return detail::validate_reflected_items(
                *m_pElement, 1, [&](std::size_t) { return std::addressof(*value); }, ctx, true);
        return std::monostate{};
    }
    Status writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        const auto& value = *static_cast<const Value*>(ptr);
        return detail::write_reflected_items(
            out, *m_pElement, value ? 1 : 0, [&](std::size_t) { return std::addressof(*value); }, f,
            c, ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<Value>::value) {
            if (supportsResultIO(f, c)) {
                Value next;
                const auto status = detail::read_reflected_items<T>(
                    in, *m_pElement, c.limits().m_maxCollection ? 1 : 0, f, c, ctx,
                    [](std::size_t count) { return count <= 1; },
                    [&](T&& value) {
                        if (next)
                            return false;
                        next.emplace(std::move(value));
                        return true;
                    });
                if (status.encounteredError())
                    return CResult<memory::any>::propagateFailure(status);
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
    Status readImpl(std::istream& in, void* ptr, const serialization::CFormat& f,
                    const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        return CType::readImpl(in, ptr, f, c, ctx);
    }
    void requireReadReplacement(const void* ptr) const override {
        const auto& value = *static_cast<const Value*>(ptr);
        if (value)
            m_pElement->requireReadReplacement(&*value);
    }
    void validate(const void* ptr) const override {
        auto& v = *static_cast<const Value*>(ptr);
        if (v)
            m_pElement->validate(&*v);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        auto child = c.sequenceElement();
        auto& v = *static_cast<const Value*>(ptr);
        validate(ptr);
        if (v && !c.limits().m_maxCollection)
            throw serialization::CLegacyException("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v ? 1 : 0, c);
        if (v) {
            serialization::detail::sequence_item_begin(s, f, c, 0);
            m_pElement->write(s, &*v, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    memory::any readDefault(std::istream& s, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(readDefaultImpl(s, f, c, ctx));
        }
        auto child = c.sequenceElement();
        auto sequence =
            serialization::detail::sequence_reader(s, f, c.limits().m_maxCollection ? 1 : 0, c);
        Value next;
        if (sequence.next()) {
            sequence.beginItem();
            next.emplace(memory::any_cast<T>(m_pElement->readDefault(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        return next;
    }
    memory::any readValue(std::istream& s, const void* current_ptr, const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(readValueImpl(s, current_ptr, f, c, ctx));
        }
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(s, f, c);
    }
    void restoreValue(void* ptr, const memory::any& a) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->restoreValueImpl(ptr, a, ctx));
            return;
        }
        auto& next = memory::any_cast<const Value&>(a);
        auto& target = *static_cast<Value*>(ptr);
        if constexpr (detail::CSafeCopyAssignment<Value>::value)
            target = next;
        else if constexpr (std::is_nothrow_move_constructible_v<T>) {
            Value staged(next);
            target.reset();
            if (staged)
                target.emplace(std::move(*staged));
        } else
            throw std::logic_error("optional element requires safe replacement");
    }
    void assignValue(void* ptr, const memory::any& a) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->assignValueImpl(ptr, a, ctx));
            return;
        }
        validate(&memory::any_cast<const Value&>(a));
        restoreValue(ptr, a);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(readImpl(s, ptr, f, c, ctx));
            return;
        }
        requireReadReplacement(ptr);
        auto next = readDefault(s, f, c);
        assignValue(ptr, next);
    }
};
template <class T> TypedType<std::optional<T>> optional_type(TypedType<T> e) {
    return make_type<COptionalType<T>>(std::move(e));
}
} // namespace lo6rs
