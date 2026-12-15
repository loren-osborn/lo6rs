/** @file
 * @brief Copyable, unnamed fixed and variable positional lists.
 */
#pragma once
#include <lo6rs/lists/virtual_list.hpp>
#include <lo6rs/reflection/array.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <algorithm>
#include <climits>

namespace lo6rs {
namespace detail {
template <class Storage> struct CPositionalListStorage;
template <class T, std::size_t N> struct CPositionalListStorage<std::array<T, N>> {
    static constexpr bool FIXED = true;
    static constexpr std::size_t EXTENT = N;
    static_assert(N <= static_cast<std::size_t>(INT32_MAX));
    static auto descriptor(TypedType<T> element_ptr) {
        return array_type<T, N>(std::move(element_ptr));
    }
};
template <class T> struct CPositionalListStorage<memory::Vector<T>> {
    static constexpr bool FIXED = false;
    static auto descriptor(TypedType<T> element_ptr) {
        return sequence_type<T, memory::CAllocator<T>>(std::move(element_ptr));
    }
};
} // namespace detail

template <class Storage> class CPositionalListType;

/// Ordinary value storage. IDs are positions, not persistent references.
/// Native at() edits bypass the semantic descriptor, just like native members.
/// Generic mutations validate the element descriptor before assignment.
template <class Storage> class CPositionalList final : public CVirtualList {
    using Traits = detail::CPositionalListStorage<Storage>;
    using T = typename Storage::value_type;
    static_assert((Traits::FIXED || !std::same_as<T, bool>) && std::is_copy_constructible_v<T> &&
                  std::is_copy_assignable_v<T>);
    friend class CPositionalListType<Storage>;
    TypedType<T> m_pElement;
    Storage m_values;

    static TypedType<T> checked(TypedType<T> element_ptr) {
        if (!element_ptr)
            throw std::invalid_argument("null list element descriptor");
        return element_ptr;
    }
    void validate() const {
        if (m_values.size() > static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("list index exhausted");
        for (const auto& value : m_values)
            m_pElement->validate(&value);
    }
    std::size_t position(std::int32_t id) const {
        if (!validId(id))
            throw std::out_of_range("invalid list position");
        return static_cast<std::size_t>(id);
    }

public:
    using Value = T;
    using NativeStorage = Storage;
    explicit CPositionalList(TypedType<T> element_ptr = value_type<T>())
        : m_pElement(checked(std::move(element_ptr))),
          m_values(memory::any_cast<Storage>(Traits::descriptor(m_pElement)->defaultValue())) {
        validate();
    }
    CPositionalList(TypedType<T> element_ptr, Storage values)
        : m_pElement(checked(std::move(element_ptr))), m_values(std::move(values)) {
        validate();
    }
    // Copyable values; rvalue construction also copies the element descriptor.
    CPositionalList(const CPositionalList&) = default;
    CPositionalList& operator=(const CPositionalList&) = default;
    ListIndexSemantics indexSemantics() const noexcept override {
        return ListIndexSemantics::POSITIONAL;
    }
    std::optional<std::size_t> fixedExtent() const noexcept override {
        if constexpr (Traits::FIXED)
            return Traits::EXTENT;
        else
            return std::nullopt;
    }
    std::size_t size() const noexcept override {
        return m_values.size();
    }
    bool validId(std::int32_t id) const noexcept override {
        return id >= 0 && static_cast<std::size_t>(id) < size();
    }
    std::vector<std::int32_t> ids() const override {
        std::vector<std::int32_t> result;
        result.reserve(size());
        for (std::size_t i = 0; i < size(); ++i)
            result.push_back(static_cast<std::int32_t>(i));
        return result;
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    const T& at(std::int32_t id) const {
        return m_values[position(id)];
    }
    T& at(std::int32_t id) {
        return m_values[position(id)];
    }
    const void* itemAddress(std::int32_t id) const override {
        return &at(id);
    }
    // Read-only iteration; native mutation remains explicit through at().
    auto begin() const noexcept {
        return m_values.cbegin();
    }
    auto end() const noexcept {
        return m_values.cend();
    }
    const Storage& values() const noexcept {
        return m_values;
    }
    bool editable() const noexcept override {
        return true;
    }
    bool canInsertAt() const noexcept override {
        return !Traits::FIXED;
    }
    bool canErase() const noexcept override {
        return !Traits::FIXED;
    }
    void assignItem(std::int32_t id, const memory::any& value) override {
        m_pElement->assignValue(&at(id), value);
    }
    void insertAt(std::int32_t id, const memory::any& value) override {
        if constexpr (Traits::FIXED) {
            CVirtualList::insertAt(id, value);
        } else {
            if (id < 0 || static_cast<std::size_t>(id) > size())
                throw std::out_of_range("invalid insertion position");
            if (size() == static_cast<std::size_t>(INT32_MAX))
                throw std::overflow_error("list index exhausted");
            const auto& element = memory::any_cast<const T&>(value);
            m_pElement->validate(&element);
            // Stage structural edits, including potentially throwing element copies.
            Storage next = m_values;
            next.insert(next.begin() + id, element);
            m_values.swap(next);
        }
    }
    void eraseId(std::int32_t id) override {
        if constexpr (Traits::FIXED) {
            CVirtualList::eraseId(id);
        } else {
            (void)position(id);
            Storage next = m_values;
            next.erase(next.begin() + id);
            m_values.swap(next);
        }
    }
};
template <class T, std::size_t N> using CFixedList = CPositionalList<std::array<T, N>>;
template <class T> using CVariableList = CPositionalList<memory::Vector<T>>;
} // namespace lo6rs

namespace lo6rs::serialization {
/// Native codec uses the default element descriptor. Explicitly constrained
/// lists must be serialized through their matching positional list CType.
template <class Storage, class F>
    requires SerializableIn<Storage, F>
struct CCodec<CPositionalList<Storage>, F> {
    using List = CPositionalList<Storage>;
    using T = typename List::Value;
    static void write(std::ostream& out, const List& list, const CContext& context) {
        if (!list.elementType().equals(*value_type<T>()))
            throw CLegacyException("non-default list requires its element descriptor");
        CCodec<Storage, F>::write(out, list.values(), context);
    }
    static List read(std::istream& in, const CContext& context) {
        auto bounded = context;
        bounded.limits().m_maxCollection =
            std::min(context.limits().m_maxCollection, static_cast<std::size_t>(INT32_MAX));
        return List(value_type<T>(), CCodec<Storage, F>::read(in, bounded));
    }
};
} // namespace lo6rs::serialization
