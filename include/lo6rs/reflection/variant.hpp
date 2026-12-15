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
    std::tuple<TypedType<T>...> m_types;
    static constexpr std::size_t COUNT = sizeof...(T);
    static_assert(COUNT <= std::numeric_limits<std::uint32_t>::max());

    // Dispatch by ordinal rather than C++ type: duplicate native alternatives
    // may have different semantic descriptors or constraints.
    template <class F> static decltype(auto) atIndex(std::size_t index, F&& action) {
        return serialization::detail::visit_variant_index<COUNT>(index, std::forward<F>(action));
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
    memory::any copyValue(const void* storage_ptr) const override {
        return snapshot(*static_cast<const Storage*>(storage_ptr));
    }
    memory::any copyBoxed(const memory::any& value) const override {
        return snapshot(memory::any_cast<const Storage&>(value));
    }
    void restoreValue(void* storage_ptr, const memory::any& value) const override {
        auto staged = snapshot(memory::any_cast<const Storage&>(value));
        auto& target = *static_cast<Storage*>(storage_ptr);
        atIndex(checkedIndex(staged),
                [&](auto i) { target.template emplace<i>(std::move(std::get<i>(staged))); });
    }
    void assignValue(void* storage_ptr, const memory::any& value) const override {
        this->validateBoxed(value);
        restoreValue(storage_ptr, value);
    }
    void write(std::ostream& out, const void* storage_ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        using namespace serialization;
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
