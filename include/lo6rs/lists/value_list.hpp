/** @file
 * @brief Ordinary owned lists with stable positional indices.
 */
#pragma once
#include <lo6rs/lists/base.hpp>
#include <lo6rs/lists/index.hpp>
#include <lo6rs/reflection/native_type.hpp>
#include <climits>

namespace lo6rs {
/// Owns values at stable slots; deleting a value never recycles its index.
template <class T, class Tag = T> class CList final : public CListBase {
    struct CEntry {
        CName m_name;
        T m_value;
    };
    memory::Vector<memory::UniquePtr<CEntry>> m_entries;
    std::size_t m_count{};
    TypedType<T> m_pElement;
    bool m_bGenericEdits;
    CResult<const CEntry*> entryImpl(std::int32_t i, CCallStackDebugContext& ctx) const {
        if (!validId(i))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid list index"));
        return m_entries[static_cast<std::size_t>(i)].get();
    }
    const CEntry& entry(std::int32_t i) const {
        CCallStackDebugContext ctx;
        return *detail::legacy_property_result(entryImpl(i, ctx));
    }

public:
    using IndexType = CListIndex<Tag>;
    explicit CList(CName n, TypedType<T> element = value_type<T>(), bool generic_edits_bool = true,
                   ListRegistration registration = ListRegistration::GLOBAL)
        : CListBase(std::move(n), registration), m_pElement(std::move(element)),
          m_bGenericEdits(generic_edits_bool) {
        if (!m_pElement)
            throw std::invalid_argument("null list element descriptor");
    }
    bool matchesNamedList(ilcpl::CTypeId value_type,
                          ilcpl::CTypeId tag_type) const noexcept override {
        return value_type == ilcpl::type_id<T>() && tag_type == ilcpl::type_id<Tag>();
    }
    std::size_t size() const noexcept override {
        return m_count;
    }
    std::vector<std::int32_t> ids() const override {
        std::vector<std::int32_t> r;
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            if (m_entries[i])
                r.push_back(static_cast<std::int32_t>(i));
        return r;
    }
    bool validId(std::int32_t i) const noexcept override {
        return i >= 0 && static_cast<std::size_t>(i) < m_entries.size() &&
               bool(m_entries[static_cast<std::size_t>(i)]);
    }
    bool valid(IndexType i) const noexcept {
        return validId(i.value());
    }
    CResult<const CName*> itemNameImpl(std::int32_t i, CCallStackDebugContext& ctx) const override {
        const auto entry = entryImpl(i, ctx);
        if (entry.encounteredError())
            return CResult<const CName*>::propagateFailure(entry);
        return &entry.value()->m_name;
    }
    const CName& itemName(std::int32_t i) const override {
        return entry(i).m_name;
    }
    const void* itemAddress(std::int32_t i) const override {
        return &entry(i).m_value;
    }
    const CType& elementType() const noexcept override {
        return *m_pElement;
    }
    const T& at(IndexType i) const {
        return entry(i.value()).m_value;
    }
    T& at(IndexType i) {
        return const_cast<T&>(std::as_const(*this).at(i));
    }
    CResult<std::int32_t> findIdImpl(std::string_view n, bool human_bool,
                                     CCallStackDebugContext& ctx) const override {
        for (std::size_t i = 0; i < m_entries.size(); ++i)
            if (m_entries[i]) {
                const auto& name = m_entries[i]->m_name;
                if ((human_bool ? name.m_human : name.m_programmatic) == n)
                    return static_cast<std::int32_t>(i);
            }
        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                               "unknown list item: " + std::string(n)));
    }
    std::int32_t findId(std::string_view n, bool human_bool = false) const override {
        CCallStackDebugContext ctx;
        return detail::legacy_property_result(findIdImpl(n, human_bool, ctx));
    }
    IndexType find(std::string_view n) const {
        return IndexType{findId(n)};
    }
    IndexType insert(CName n, T value) {
        n.validate();
        for (const auto& existing : m_entries)
            if (existing && (existing->m_name.m_programmatic == n.m_programmatic ||
                             existing->m_name.m_human == n.m_human))
                throw std::invalid_argument("duplicate item name");
        if (m_entries.size() >= static_cast<std::size_t>(INT32_MAX))
            throw std::overflow_error("list index exhausted");
        m_pElement->validate(&value);
        auto i = static_cast<std::int32_t>(m_entries.size());
        m_entries.push_back(memory::make_unique<CEntry>(CEntry{std::move(n), std::move(value)}));
        ++m_count;
        return IndexType{i};
    }
    bool editable() const noexcept override {
        return m_bGenericEdits && std::is_copy_constructible_v<T> && std::is_copy_assignable_v<T>;
    }
    bool canErase() const noexcept override {
        return editable();
    }
    std::int32_t insertValue(CName n, const memory::any& v) override {
        if (!editable())
            throw std::logic_error("read-only list");
        if constexpr (std::is_copy_constructible_v<T>)
            return insert(std::move(n), memory::any_cast<const T&>(v)).value();
        else
            throw std::logic_error("noncopyable list value");
    }
    void assignItem(std::int32_t id, const memory::any& v) override {
        if (!editable())
            throw std::logic_error("read-only list");
        m_pElement->assignValue(&at(IndexType{id}), v);
    }
    void eraseId(std::int32_t id) override {
        if (!editable())
            throw std::logic_error("read-only list");
        erase(IndexType{id});
    }
    void erase(IndexType i) {
        if (!valid(i))
            throw std::out_of_range("invalid list index");
        m_entries[static_cast<std::size_t>(i.value())].reset();
        --m_count;
    }
};
} // namespace lo6rs
