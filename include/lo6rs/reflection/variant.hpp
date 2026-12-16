/** @file
 * @brief Explicit discriminated semantic alternatives over native std::variant storage.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>
#include <limits>
#include <variant>

namespace lo6rs {
/// The initial variant contract permits copyable alternatives with nonthrowing
/// move construction. This makes staged replacement safe even across different
/// alternatives, without requiring a common assignment operation.
template <class... T>
concept VariantStorage = sizeof...(T) > 0 && (std::copy_constructible<T> && ...) &&
                         (std::is_nothrow_move_constructible_v<T> && ...);

template <class... T>
    requires VariantStorage<T...>
class CVariantType final
    : public CCapabilityType<CVariantType<T...>, CNativeTypeBase<std::variant<T...>>> {
    using Storage = std::variant<T...>;
    using Status = CType::OperationResult;
    using BoxedResult = CResult<memory::any>;
    std::tuple<TypedType<T>...> m_types;
    static constexpr std::size_t COUNT = sizeof...(T);
    static_assert(COUNT <= std::numeric_limits<std::uint32_t>::max());

    // Dispatch by ordinal rather than C++ type: duplicate native alternatives
    // may have different semantic descriptors or constraints.
    template <class F> static decltype(auto) atIndex(std::size_t index, F&& action) {
        return serialization::detail::visit_variant_index<COUNT>(index, std::forward<F>(action));
    }
    template <std::size_t I = 0, class F>
    static auto atIndexImpl(std::size_t index, F&& action, CCallStackDebugContext& ctx)
        -> decltype(action(std::integral_constant<std::size_t, 0>{})) {
        if (index == I)
            return action(std::integral_constant<std::size_t, I>{});
        if constexpr (I + 1 < COUNT)
            return atIndexImpl<I + 1>(index, std::forward<F>(action), ctx);
        else
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid variant alternative"));
    }
    static std::size_t checkedIndex(const Storage& value) {
        if (value.valueless_by_exception())
            throw std::invalid_argument("valueless native variant");
        return value.index();
    }
    Storage snapshot(const Storage& value) const {
        return atIndex(checkedIndex(value), [&](auto i) -> Storage {
            using A = std::variant_alternative_t<i, Storage>;
            auto boxed = std::get<i>(m_types)->copyValue(&std::get<i>(value));
            return Storage(std::in_place_index<i>, memory::any_cast<A>(std::move(boxed)));
        });
    }

    Status checkActive(const void* ptr, CCallStackDebugContext& ctx, bool replacement_bool) const {
        if (!supportsResultValueOperations())
            return replacement_bool ? CType::requireReadReplacementImpl(ptr, ctx)
                                    : CType::validateImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        const auto& native = *static_cast<const Storage*>(ptr);
        if (native.valueless_by_exception()) {
            if (replacement_bool)
                return std::monostate{};
            LO6RS_FAIL(ctx, CError("valueless native variant"));
        }
        return atIndexImpl(
            native.index(),
            [&](auto i) {
                CCallStackDebugContext::CFrame frame(ctx,
                                                     {"variant alternative " + std::to_string(i)});
                const auto& type = *std::get<i>(m_types);
                return replacement_bool ? type.requireReadReplacementImpl(&std::get<i>(native), ctx)
                                        : type.validateImpl(&std::get<i>(native), ctx);
            },
            ctx);
    }
    template <std::size_t I>
    static BoxedResult makeAlternative(BoxedResult boxed, CCallStackDebugContext& ctx) {
        using A = std::variant_alternative_t<I, Storage>;
        auto value = detail::take_fresh_success(std::move(boxed));
        auto* value_ptr = memory::any_cast<A>(&value);
        if (!value_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed variant alternative"));
        return memory::any(Storage(std::in_place_index<I>, std::move(*value_ptr)));
    }

public:
    explicit CVariantType(TypedType<T>... types) : m_types(std::move(types)...) {
        if (!std::apply([](const auto&... type_ptr) { return (bool(type_ptr) && ...); }, m_types))
            throw std::invalid_argument("null variant alternative descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::VARIANT;
    }
    std::size_t capAlternativeCount() const noexcept {
        return COUNT;
    }
    CResult<const CType*> capAlternativeTypeImpl(std::size_t index,
                                                 CCallStackDebugContext& ctx) const {
        return atIndexImpl(
            index, [&](auto i) -> CResult<const CType*> { return std::get<i>(m_types).get(); },
            ctx);
    }
    CResult<std::size_t> capAlternativeIndexImpl(const void* storage_ptr,
                                                 CCallStackDebugContext& ctx) const {
        if (!storage_ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        const auto& native = *static_cast<const Storage*>(storage_ptr);
        if (native.valueless_by_exception())
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "valueless native variant"));
        return native.index();
    }
    CResult<std::size_t> capActiveAlternativeImpl(const memory::any& value,
                                                  CCallStackDebugContext& ctx) const {
        const auto* native_ptr = memory::any_cast<Storage>(&value);
        if (!native_ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed variant type"));
        return capAlternativeIndexImpl(native_ptr, ctx);
    }
    BoxedResult capAlternativeValueImpl(const memory::any& value,
                                        CCallStackDebugContext& ctx) const {
        const auto index = capActiveAlternativeImpl(value, ctx);
        if (index.encounteredError())
            return BoxedResult::propagateFailure(index);
        const auto& native = *memory::any_cast<Storage>(&value);
        return atIndexImpl(
            index.value(),
            [&](auto i) {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"copy variant alternative " + std::to_string(i)});
                return std::get<i>(m_types)->copyValueImpl(&std::get<i>(native), ctx);
            },
            ctx);
    }
    BoxedResult capComposeAlternativeImpl(std::size_t index, const memory::any& value,
                                          CCallStackDebugContext& ctx) const {
        return atIndexImpl(
            index,
            [&](auto i) -> BoxedResult {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"compose variant alternative " + std::to_string(i)});
                using A = std::variant_alternative_t<i, Storage>;
                const auto& type = *std::get<i>(m_types);
                const auto valid = type.validateBoxedImpl(value, ctx);
                if (valid.encounteredError())
                    return BoxedResult::propagateFailure(valid);
                const auto* ptr = memory::any_cast<A>(&value);
                if (!ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong boxed variant alternative"));
                auto copied = type.copyValueImpl(ptr, ctx);
                if (copied.encounteredError())
                    return copied;
                return makeAlternative<i>(std::move(copied), ctx);
            },
            ctx);
    }
    CResult<void*> capAlternativeAddressImpl(void* storage_ptr, CCallStackDebugContext& ctx) const {
        const auto index = capAlternativeIndexImpl(storage_ptr, ctx);
        if (index.encounteredError())
            return CResult<void*>::propagateFailure(index);
        auto& native = *static_cast<Storage*>(storage_ptr);
        return atIndexImpl(
            index.value(), [&](auto i) -> CResult<void*> { return &std::get<i>(native); }, ctx);
    }
    const CType* capAlternativeType(std::size_t index) const {
        return atIndex(index, [&](auto i) -> const CType* { return std::get<i>(m_types).get(); });
    }
    std::size_t capAlternativeIndex(const void* storage_ptr) const {
        return checkedIndex(*static_cast<const Storage*>(storage_ptr));
    }
    std::size_t capActiveAlternative(const memory::any& value) const {
        return checkedIndex(memory::any_cast<const Storage&>(value));
    }
    memory::any capAlternativeValue(const memory::any& value) const {
        const auto& native = memory::any_cast<const Storage&>(value);
        return atIndex(checkedIndex(native), [&](auto i) {
            return std::get<i>(m_types)->copyValue(&std::get<i>(native));
        });
    }
    memory::any capComposeAlternative(std::size_t index, const memory::any& value) const {
        return atIndex(index, [&](auto i) -> memory::any {
            using A = std::variant_alternative_t<i, Storage>;
            const auto& type = *std::get<i>(m_types);
            type.validateBoxed(value);
            auto boxed = type.copyBoxed(value);
            return Storage(std::in_place_index<i>, memory::any_cast<A>(std::move(boxed)));
        });
    }
    void* capAlternativeAddress(void* storage_ptr) const {
        auto& native = *static_cast<Storage*>(storage_ptr);
        return atIndex(checkedIndex(native), [&](auto i) -> void* { return &std::get<i>(native); });
    }
    void capVisitResourceReferences(const void* storage_ptr,
                                    const ResourceReferenceVisitor& visit) const {
        const auto& native = *static_cast<const Storage*>(storage_ptr);
        atIndex(checkedIndex(native), [&](auto i) {
            std::get<i>(m_types)->visitResourceReferences(&std::get<i>(native), visit);
        });
    }
    bool equals(const CType& other) const noexcept override {
        auto* other_ptr = object_cast<const CVariantType>(&other);
        if (!other_ptr)
            return false;
        for (std::size_t i = 0; i < COUNT; ++i)
            if (!capAlternativeType(i)->equals(*other_ptr->capAlternativeType(i)))
                return false;
        return true;
    }
    bool supportsResultValueOperations() const noexcept override {
        return std::apply(
            [](const auto&... types) { return (types->supportsResultValueOperations() && ...); },
            m_types);
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        using namespace serialization;
        return supportsResultValueOperations() &&
               serialization::detail::has_result_sequence(f, c) &&
               serialization::detail::supports_result_dispatch<std::uint32_t>(
                   static_cast<ConfiguredFormats*>(nullptr), f) &&
               std::apply(
                   [&](const auto&... types) { return (types->supportsResultIO(f, c) && ...); },
                   m_types);
    }
    Status validateImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        return checkActive(ptr, ctx, false);
    }
    Status requireReadReplacementImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        return checkActive(ptr, ctx, true);
    }
    Status validateBoxedImpl(const memory::any& value, CCallStackDebugContext& ctx) const override {
        const auto* native_ptr = memory::any_cast<Storage>(&value);
        if (!native_ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed variant type"));
        return validateImpl(native_ptr, ctx);
    }
    BoxedResult copyValueImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::copyValueImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        const auto index = capAlternativeIndexImpl(ptr, ctx);
        if (index.encounteredError())
            return BoxedResult::propagateFailure(index);
        const auto& native = *static_cast<const Storage*>(ptr);
        return atIndexImpl(
            index.value(),
            [&](auto i) -> BoxedResult {
                CCallStackDebugContext::CFrame frame(
                    ctx, {"copy variant alternative " + std::to_string(i)});
                auto boxed = std::get<i>(m_types)->copyValueImpl(&std::get<i>(native), ctx);
                if (boxed.encounteredError())
                    return BoxedResult::propagateFailure(boxed);
                return makeAlternative<i>(std::move(boxed), ctx);
            },
            ctx);
    }
    Status restoreValueImpl(void* ptr, const memory::any& value,
                            CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::restoreValueImpl(ptr, value, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        const auto* native_ptr = memory::any_cast<Storage>(&value);
        if (!native_ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed variant type"));
        auto copied = copyValueImpl(native_ptr, ctx);
        if (copied.encounteredError())
            return Status::propagateFailure(copied);
        auto boxed = detail::take_fresh_success(std::move(copied));
        auto* staged_ptr = memory::any_cast<Storage>(&boxed);
        auto& target = *static_cast<Storage*>(ptr);
        return atIndexImpl(
            staged_ptr->index(),
            [&](auto i) -> Status {
                target.template emplace<i>(std::move(std::get<i>(*staged_ptr)));
                return std::monostate{};
            },
            ctx);
    }
    Status assignValueImpl(void* ptr, const memory::any& value,
                           CCallStackDebugContext& ctx) const override {
        auto valid = validateBoxedImpl(value, ctx);
        if (valid.encounteredError())
            return valid;
        return restoreValueImpl(ptr, value, ctx);
    }
    BoxedResult copyBoxedImpl(const memory::any& value,
                              CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::copyBoxedImpl(value, ctx);
        const auto* ptr = memory::any_cast<Storage>(&value);
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE, "wrong boxed variant type"));
        return copyValueImpl(ptr, ctx);
    }
    Status constructOwnedValueImpl(void* ptr, const memory::any& value,
                                   CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        auto valid = validateBoxedImpl(value, ctx);
        if (valid.encounteredError())
            return valid;
        std::construct_at(static_cast<Storage*>(ptr), *memory::any_cast<Storage>(&value));
        return std::monostate{};
    }
    Status writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        using namespace serialization;
        using namespace serialization::detail;
        CCallStackDebugContext::CFrame frame(
            ctx, {"reflected variant write", {}, std::string(c.field().m_name)});
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return valid;
        if (c.limits().m_maxCollection < 2)
            LO6RS_FAIL(ctx, CError("variant collection limit exceeded"));
        auto child = c.sequenceElementImpl(ctx);
        if (child.encounteredError())
            return Status::propagateFailure(child);
        const auto& native = *static_cast<const Storage*>(ptr);
        auto index = static_cast<std::uint32_t>(native.index());
        auto supported = atIndexImpl(
            index,
            [&](auto i) -> Status {
                if (!std::get<i>(m_types)->supportsResultIO(f, child.value()))
                    LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                           "variant alternative codec not migrated"));
                return std::monostate{};
            },
            ctx);
        if (supported.encounteredError())
            return supported;
        auto opening = sequence_begin_impl(out, f, 2, c, ctx);
        if (opening.encounteredError())
            return opening;
        auto write_item = [&](std::size_t ordinal, auto&& action) -> Status {
            CCallStackDebugContext::CFrame item_frame(
                ctx, {"write variant item " + std::to_string(ordinal)});
            auto begin = sequence_item_begin_impl(out, f, c, ordinal, ctx);
            if (begin.encounteredError())
                return begin;
            auto payload = action();
            if (payload.encounteredError())
                return payload;
            return sequence_item_end_impl(out, f, c, ctx);
        };
        auto first = write_item(0, [&] {
            return write_result_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, index,
                                         child.value(), ctx);
        });
        if (first.encounteredError())
            return first;
        auto second = write_item(1, [&] {
            return atIndexImpl(
                index,
                [&](auto i) {
                    return std::get<i>(m_types)->writeImpl(out, &std::get<i>(native), f,
                                                           child.value(), ctx);
                },
                ctx);
        });
        if (second.encounteredError())
            return second;
        return sequence_end_impl(out, f, c, ctx);
    }
    BoxedResult readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                const serialization::CContext& c,
                                CCallStackDebugContext& ctx) const override {
        using namespace serialization;
        using namespace serialization::detail;
        CCallStackDebugContext::CFrame frame(
            ctx, {"reflected variant read", {}, std::string(c.field().m_name)});
        if (!supportsResultIO(f, c))
            return CType::readDefaultImpl(in, f, c, ctx);
        if (c.limits().m_maxCollection < 2)
            LO6RS_FAIL(ctx, CError("variant collection limit exceeded"));
        auto child = c.sequenceElementImpl(ctx);
        if (child.encounteredError())
            return BoxedResult::propagateFailure(child);
        auto opened = sequence_reader_impl(in, f, 2, c, ctx);
        if (opened.encounteredError())
            return BoxedResult::propagateFailure(opened);
        auto sequence = ::lo6rs::detail::take_fresh_success(std::move(opened));
        auto index = read_framed_item_impl(
            sequence,
            [&](const auto& nested) {
                return read_result_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr),
                                                           f, in, nested, ctx);
            },
            child.value(), "read variant ordinal", "missing variant alternative index", ctx);
        if (index.encounteredError())
            return BoxedResult::propagateFailure(index);
        if (index.value() >= COUNT)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid variant alternative"));
        auto payload = read_framed_item_impl(
            sequence,
            [&](const auto& nested) {
                return atIndexImpl(
                    index.value(),
                    [&](auto i) {
                        return std::get<i>(m_types)->readDefaultImpl(in, f, nested, ctx);
                    },
                    ctx);
            },
            child.value(), "read variant alternative", "missing variant alternative", ctx);
        if (payload.encounteredError())
            return payload;
        auto end = sequence.finishImpl(ctx);
        if (end.encounteredError())
            return BoxedResult::propagateFailure(end);
        return atIndexImpl(
            index.value(),
            [&](auto i) -> BoxedResult {
                auto valid = std::get<i>(m_types)->validateBoxedImpl(payload.value(), ctx);
                if (valid.encounteredError())
                    return BoxedResult::propagateFailure(valid);
                return makeAlternative<i>(std::move(payload), ctx);
            },
            ctx);
    }
    BoxedResult readValueImpl(std::istream& in, const void* ptr, const serialization::CFormat& f,
                              const serialization::CContext& c,
                              CCallStackDebugContext& ctx) const override {
        if (ptr)
            return CType::readValueImpl(in, ptr, f, c, ctx);
        return readDefaultImpl(in, f, c, ctx);
    }
    Status readImpl(std::istream& in, void* ptr, const serialization::CFormat& f,
                    const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null variant storage"));
        return CType::readImpl(in, ptr, f, c, ctx);
    }
    void requireReadReplacement(const void* storage_ptr) const override {
        const auto& native = *static_cast<const Storage*>(storage_ptr);
        if (!native.valueless_by_exception())
            atIndex(checkedIndex(native), [&](auto i) {
                std::get<i>(m_types)->requireReadReplacement(&std::get<i>(native));
            });
    }
    void validate(const void* storage_ptr) const override {
        const auto& native = *static_cast<const Storage*>(storage_ptr);
        atIndex(checkedIndex(native),
                [&](auto i) { std::get<i>(m_types)->validate(&std::get<i>(native)); });
    }
    memory::any defaultValue() const override {
        return capComposeAlternative(0, std::get<0>(m_types)->defaultValue());
    }
    BoxedResult defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if (!supportsResultValueOperations())
            return CType::defaultValueImpl(ctx);
        auto value = std::get<0>(m_types)->defaultValueImpl(ctx);
        if (value.encounteredError())
            return value;
        return capComposeAlternativeImpl(0, value.value(), ctx);
    }
    memory::any copyValue(const void* storage_ptr) const override {
        return snapshot(*static_cast<const Storage*>(storage_ptr));
    }
    memory::any copyBoxed(const memory::any& value) const override {
        return snapshot(memory::any_cast<const Storage&>(value));
    }
    void restoreValue(void* storage_ptr, const memory::any& value) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(restoreValueImpl(storage_ptr, value, ctx));
            return;
        }
        auto staged = snapshot(memory::any_cast<const Storage&>(value));
        auto& target = *static_cast<Storage*>(storage_ptr);
        atIndex(checkedIndex(staged),
                [&](auto i) { target.template emplace<i>(std::move(std::get<i>(staged))); });
    }
    void assignValue(void* storage_ptr, const memory::any& value) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(assignValueImpl(storage_ptr, value, ctx));
            return;
        }
        this->validateBoxed(value);
        restoreValue(storage_ptr, value);
    }
    void write(std::ostream& out, const void* storage_ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        using namespace serialization;
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)::lo6rs::detail::legacy_property_result(writeImpl(out, storage_ptr, f, c, ctx));
            return;
        }
        validate(storage_ptr);
        if (c.limits().m_maxCollection < 2)
            throw CLegacyException("variant collection limit exceeded");
        auto child = c.sequenceElement();
        const auto& native = *static_cast<const Storage*>(storage_ptr);
        auto index = static_cast<std::uint32_t>(checkedIndex(native));
        serialization::detail::sequence_begin(out, f, 2, c);
        serialization::detail::sequence_item_begin(out, f, c, 0);
        write_dispatch(static_cast<ConfiguredFormats*>(nullptr), f, out, index, child);
        serialization::detail::sequence_item_end(out, f, c);
        serialization::detail::sequence_item_begin(out, f, c, 1);
        atIndex(index,
                [&](auto i) { std::get<i>(m_types)->write(out, &std::get<i>(native), f, child); });
        serialization::detail::sequence_item_end(out, f, c);
        serialization::detail::sequence_end(out, f, c);
    }
    memory::any readDefault(std::istream& in, const serialization::CFormat& f,
                            const serialization::CContext& c) const override {
        using namespace serialization;
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            return ::lo6rs::detail::legacy_property_result(readDefaultImpl(in, f, c, ctx));
        }
        if (c.limits().m_maxCollection < 2)
            throw CLegacyException("variant collection limit exceeded");
        auto child = c.sequenceElement();
        auto sequence = serialization::detail::sequence_reader(in, f, 2, c);
        if (!sequence.next())
            throw CLegacyException("missing variant alternative index");
        sequence.beginItem();
        auto index =
            read_dispatch<std::uint32_t>(static_cast<ConfiguredFormats*>(nullptr), f, in, child);
        sequence.item();
        if (index >= COUNT || !sequence.next())
            throw CLegacyException("invalid or missing variant alternative");
        sequence.beginItem();
        auto result =
            capComposeAlternative(index, capAlternativeType(index)->readDefault(in, f, child));
        sequence.item();
        sequence.finish();
        return result;
    }
    memory::any readValue(std::istream& in, const void* current_ptr,
                          const serialization::CFormat& f,
                          const serialization::CContext& c) const override {
        if (current_ptr)
            requireReadReplacement(current_ptr);
        return readDefault(in, f, c);
    }
    void read(std::istream& in, void* storage_ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        requireReadReplacement(storage_ptr);
        assignValue(storage_ptr, readDefault(in, f, c));
    }
};
template <class... T>
    requires VariantStorage<T...>
TypedType<std::variant<T...>> variant_type(TypedType<T>... types) {
    return make_type<CVariantType<T...>>(std::move(types)...);
}
} // namespace lo6rs
