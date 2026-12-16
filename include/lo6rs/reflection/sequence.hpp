/** @file
 * @brief Variable-length sequence descriptors.
 */
#pragma once
#include <lo6rs/reflection/collection_results.hpp>

namespace lo6rs {
template <class T, class A = std::allocator<T>, SemanticKind Semantic = SemanticKind::NONE>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
class CSequenceType final
    : public CCapabilityType<CSequenceType<T, A, Semantic>, CNativeTypeBase<std::vector<T, A>>> {
    TypedType<T> m_pElement;
    using Storage = std::vector<T, A>;
    using Status = CType::OperationResult;

    Status stageRead(std::istream& in, Storage& next, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const {
        if constexpr (detail::CResultNativeStorage<Storage>::value) {
            const auto status = detail::read_reflected_items<T>(
                in, *m_pElement, c.limits().m_maxCollection, f, c, ctx,
                [&](std::size_t count) {
                    if (count > next.max_size())
                        return false;
                    next.reserve(count);
                    return true;
                },
                [&](T&& value) {
                    if (next.size() == next.max_size())
                        return false;
                    next.emplace_back(std::move(value));
                    return true;
                });
            if (status.encounteredError())
                return status;
            return validateImpl(&next, ctx);
        } else
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "sequence storage not migrated"));
    }

public:
    explicit CSequenceType(TypedType<T> e) : m_pElement(std::move(e)) {
        if (!m_pElement)
            throw std::invalid_argument("null element type");
    }
    SemanticKind capSemanticKind() const noexcept
        requires(Semantic != SemanticKind::NONE)
    {
        return Semantic;
    }
    TypeKind kind() const noexcept override {
        return TypeKind::SEQUENCE;
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (std::size_t i = 0; i < capElementCount(ptr); ++i)
            m_pElement->visitResourceReferences(capElementAddress(ptr, i), visit);
    }
    const CType* capElementType() const noexcept {
        return m_pElement.get();
    }
    bool equals(const CType& r) const noexcept override {
        auto p = object_cast<const CSequenceType>(&r);
        return p && m_pElement->equals(*p->m_pElement);
    }
    CResult<std::size_t> capElementCountImpl(const void* ptr, CCallStackDebugContext& ctx) const {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null collection storage"));
        return std::size_t(static_cast<const Storage*>(ptr)->size());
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
            Storage next = [] {
                if constexpr (memory::is_pmr_allocator<A, T>)
                    return Storage(memory::resource());
                else
                    return Storage{};
            }();
            if (values.size() > next.max_size())
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "sequence extent exceeded"));
            next.reserve(values.size());
            for (std::size_t i = 0; i < values.size(); ++i) {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"compose sequence element " + std::to_string(i)});
                auto value = detail::copy_collection_element_impl<T>(*m_pElement, values[i], ctx);
                if (value.encounteredError())
                    return Result::propagateFailure(value);
                next.emplace_back(detail::take_fresh_success(std::move(value)));
            }
            return memory::any(std::move(next));
        } else
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "collection elements cannot be copied"));
    }
    std::vector<memory::any> capElements(const memory::any& a) const {
        using Storage = std::vector<T, A>;
        auto& v = memory::any_cast<const Storage&>(a);
        std::vector<memory::any> result;
        auto n = capElementCount(&v);
        result.reserve(n);
        for (std::size_t i = 0; i < n; ++i)
            result.push_back(m_pElement->copyValue(capElementAddress(&v, i)));
        return result;
    }
    memory::any capCompose(const std::vector<memory::any>& values) const {
        using Storage = std::vector<T, A>;
        Storage result = [] {
            if constexpr (memory::is_pmr_allocator<A, T>)
                return Storage(memory::resource());
            else
                return Storage{};
        }();
        result.reserve(values.size());
        for (auto& value : values) {
            auto& v = memory::any_cast<const T&>(value);
            m_pElement->validate(&v);
            result.push_back(v);
        }
        return result;
    }
    std::size_t capElementCount(const void* ptr) const {
        return static_cast<const std::vector<T, A>*>(ptr)->size();
    }
    const void* capElementAddress(const void* ptr, std::size_t i) const {
        return &static_cast<const std::vector<T, A>*>(ptr)->at(i);
    }
    void* capElementAddress(void* ptr, std::size_t i) const {
        return &static_cast<std::vector<T, A>*>(ptr)->at(i);
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<Storage>::value) {
            if (supportsResultValueOperations()) {
                if constexpr (memory::is_pmr_value<Storage>)
                    return memory::any(Storage(memory::resource()));
                else
                    return memory::any(Storage{});
            }
        }
        return CType::defaultValueImpl(ctx);
    }
    bool supportsResultValueOperations() const noexcept override {
        return detail::CResultNativeStorage<Storage>::value &&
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
            return CNativeTypeBase<Storage>::validateImpl(ptr, ctx);
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::validate_reflected_items(
            *m_pElement, values.size(), [&](std::size_t i) { return std::addressof(values[i]); },
            ctx, false);
    }
    Status requireReadReplacementImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations() || !ptr)
            return CNativeTypeBase<Storage>::requireReadReplacementImpl(ptr, ctx);
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::validate_reflected_items(
            *m_pElement, values.size(), [&](std::size_t i) { return std::addressof(values[i]); },
            ctx, true);
    }
    Status writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null native storage"));
        const auto& values = *static_cast<const Storage*>(ptr);
        return detail::write_reflected_items(
            out, *m_pElement, values.size(),
            [&](std::size_t i) { return std::addressof(values[i]); }, f, c, ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<Storage>::value) {
            if (supportsResultIO(f, c)) {
                Storage next = [] {
                    if constexpr (memory::is_pmr_allocator<A, T>)
                        return Storage(memory::resource());
                    else
                        return Storage{};
                }();
                const auto status = stageRead(in, next, f, c, ctx);
                if (status.encounteredError())
                    return CResult<memory::any>::propagateFailure(status);
                return memory::any(std::move(next));
            }
        }
        return CType::readDefaultImpl(in, f, c, ctx);
    }
    Status readImpl(std::istream& in, void* ptr, const serialization::CFormat& f,
                    const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "sequence read not migrated"));
        const auto replace = requireReadReplacementImpl(ptr, ctx);
        if (replace.encounteredError())
            return replace;
        auto& target = *static_cast<Storage*>(ptr);
        Storage next(target.get_allocator());
        const auto status = stageRead(in, next, f, c, ctx);
        if (status.encounteredError())
            return status;
        target.swap(next);
        return std::monostate{};
    }
    void requireReadReplacement(const void* ptr) const override {
        for (const auto& value : *static_cast<const std::vector<T, A>*>(ptr))
            m_pElement->requireReadReplacement(&value);
    }
    void validate(const void* ptr) const override {
        for (auto& x : *static_cast<const std::vector<T, A>*>(ptr))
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
        auto& v = *static_cast<const std::vector<T, A>*>(ptr);
        if (v.size() > c.limits().m_maxCollection)
            throw serialization::CLegacyException("collection limit exceeded");
        serialization::detail::sequence_begin(s, f, v.size(), c);
        std::size_t index = 0;
        for (auto& x : v) {
            serialization::detail::sequence_item_begin(s, f, c, index++);
            m_pElement->write(s, &x, f, child);
            serialization::detail::sequence_item_end(s, f, c);
        }
        serialization::detail::sequence_end(s, f, c);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(readImpl(s, ptr, f, c, ctx));
            return;
        }
        requireReadReplacement(ptr);
        auto child = c.sequenceElement();
        auto sequence = serialization::detail::sequence_reader(s, f, c.limits().m_maxCollection, c);
        auto& target = *static_cast<std::vector<T, A>*>(ptr);
        std::vector<T, A> next(target.get_allocator());
        next.reserve(sequence.reserveHint());
        while (sequence.next()) {
            sequence.beginItem();
            next.emplace_back(memory::any_cast<T>(m_pElement->readDefault(s, f, child)));
            sequence.item();
        }
        sequence.finish();
        validate(&next);
        target.swap(next);
    }
};
template <class T, class A = std::allocator<T>>
    requires(!std::same_as<T, bool>) && std::default_initializable<A> &&
            (std::allocator_traits<A>::is_always_equal::value || memory::is_pmr_allocator<A, T>)
TypedType<std::vector<T, A>> sequence_type(TypedType<T> e) {
    return make_type<CSequenceType<T, A>>(std::move(e));
}
} // namespace lo6rs
