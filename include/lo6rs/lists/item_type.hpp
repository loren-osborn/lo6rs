/** @file
 * @brief Named identity descriptors for ordinary list references.
 */
#pragma once
#include <lo6rs/lists/value_list.hpp>

namespace lo6rs {
/// A persistent ordinary list reference, written by name rather than local index.
template <class T, class Tag, class Index = CListIndex<Tag>>
class CListItemType final
    : public CCapabilityType<CListItemType<T, Tag, Index>, CNativeTypeBase<Index>> {
    using List = CList<T, Tag>;
    List& (*m_pAccessor)();
    bool m_bNullable;
    static constexpr bool CONTEXTUAL = std::same_as<Index, CContextListIndex<Tag>>;
    CResult<const CListBase*> listForImpl(const Index& index, CCallStackDebugContext& ctx) const {
        if constexpr (CONTEXTUAL) {
            if (index.owner()) {
                const auto* list_ptr = index.owner().get();
                if (!list_ptr->matchesNamedList(ilcpl::type_id<T>(), ilcpl::type_id<Tag>()))
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                           "incompatible contextual named list"));
                return list_ptr;
            }
        }
        return &m_pAccessor();
    }
    const CListBase& listFor(const Index& index) const {
        CCallStackDebugContext ctx;
        auto result = listForImpl(index, ctx);
        if (result.encounteredError())
            throw std::invalid_argument(result.describeError());
        return *result.value();
    }
    Index makeIndex(std::int32_t value, std::shared_ptr<List> list_ptr) const {
        if constexpr (CONTEXTUAL)
            return Index{value, std::move(list_ptr)};
        else {
            if (list_ptr)
                throw serialization::CLegacyException(
                    "compact list index cannot retain an asset catalog");
            return Index{value};
        }
    }

public:
    CListItemType(List& (*accessor_ptr)(), bool nullable_bool)
        : m_pAccessor(accessor_ptr), m_bNullable(nullable_bool) {
        if (!m_pAccessor)
            throw std::invalid_argument("null list accessor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::LIST_ITEM;
    }
    bool capNullable() const noexcept {
        return m_bNullable;
    }
    const CListBase* capTargetList() const {
        return &m_pAccessor();
    }
    const CListBase* capTargetListFor(const memory::any& a) const {
        return &listFor(memory::any_cast<const Index&>(a));
    }
    const CListBase* capTargetList(const serialization::CContext& c) const {
        auto owner_ptr = c.catalog<List>();
        if constexpr (!CONTEXTUAL)
            if (owner_ptr)
                throw serialization::CLegacyException(
                    "compact list index cannot retain an asset catalog");
        return owner_ptr ? owner_ptr.get() : &m_pAccessor();
    }
    memory::any capListValueLike(std::int32_t id, const memory::any& a) const {
        if constexpr (CONTEXTUAL) {
            const auto& current = memory::any_cast<const Index&>(a);
            Index v{id, current.owner()};
            validate(&v);
            return v;
        } else
            return capListValue(id);
    }
    std::int32_t capListIndex(const memory::any& a) const {
        auto v = memory::any_cast<Index>(a);
        validate(&v);
        return v.value();
    }
    memory::any capListValue(std::int32_t id) const {
        Index v{id};
        validate(&v);
        return v;
    }
    bool equals(const CType& rhs) const noexcept override {
        auto p = object_cast<const CListItemType>(&rhs);
        return p && p->m_pAccessor == m_pAccessor && p->m_bNullable == m_bNullable;
    }
    bool supportsResultValueOperations() const noexcept override {
        return true;
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        if (!serialization::detail::supports_string_result(f, c))
            return false;
        const auto* document_ptr = serialization::detail::context_execution(c).m_pBinaryDocument;
        return f.m_type != ilcpl::type_id<serialization::CBinary>() || !document_ptr ||
               document_ptr->supportsResultResourceNames();
    }
    CType::OperationResult validateImpl(const void* ptr,
                                        CCallStackDebugContext& ctx) const override {
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null list index storage"));
        const auto& index = *static_cast<const Index*>(ptr);
        if (index.isNull() && m_bNullable)
            return std::monostate{};
        const auto list = listForImpl(index, ctx);
        if (list.encounteredError())
            return CType::OperationResult::propagateFailure(list);
        if (!list.value()->validId(index.value()))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "invalid list reference"));
        return std::monostate{};
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        Index index{};
        const auto valid = validateImpl(&index, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(index);
    }
    void validate(const void* ptr) const override {
        CCallStackDebugContext ctx;
        auto result = validateImpl(ptr, ctx);
        if (result.encounteredError() &&
            result.getError()->code() == ErrorCode::INVALID_PROPERTY_STORAGE)
            throw std::invalid_argument(result.describeError());
        (void)detail::legacy_property_result(std::move(result));
    }
    CType::OperationResult writeImpl(std::ostream& s, const void* ptr,
                                     const serialization::CFormat& f,
                                     const serialization::CContext& c,
                                     CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "named list codec not migrated"));
        const auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return valid;
        const auto& index = *static_cast<const Index*>(ptr);
        const auto* document_ptr = serialization::detail::context_execution(c).m_pBinaryDocument;
        if (index.isNull() &&
            (f.m_type != ilcpl::type_id<serialization::CBinary>() || !document_ptr))
            return serialization::detail::write_string_result(s, {}, f, c, ctx);
        const auto list = listForImpl(index, ctx);
        if (list.encounteredError())
            return CType::OperationResult::propagateFailure(list);
        if (c.knowledge().m_pAssetContext && !index.isNull()) {
            auto owner_ptr = c.catalog<List>();
            if constexpr (!CONTEXTUAL)
                if (owner_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                           "compact list index cannot retain an asset catalog"));
            if (list.value() != (owner_ptr ? owner_ptr.get() : &m_pAccessor()))
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                  "named list reference belongs to a different asset catalog"));
        }
        std::string name;
        if (!index.isNull()) {
            const auto named = list.value()->itemNameImpl(index.value(), ctx);
            if (named.encounteredError())
                return CType::OperationResult::propagateFailure(named);
            const auto& n = *named.value();
            name = f.m_bHumanReadable ? n.m_human : n.m_programmatic;
        }
        if (f.m_type == ilcpl::type_id<serialization::CBinary>())
            if (auto* document_ptr = serialization::detail::context_execution(c).m_pBinaryDocument)
                return document_ptr->writeResourceNameImpl(s, list.value()->name().m_programmatic,
                                                           name, c, ctx);
        return serialization::detail::write_string_result(s, name, f, c, ctx);
    }
    CResult<memory::any> readDefaultImpl(std::istream& s, const serialization::CFormat& f,
                                         const serialization::CContext& c,
                                         CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "named list codec not migrated"));
        auto owner_ptr = c.catalog<List>();
        if constexpr (!CONTEXTUAL)
            if (owner_ptr)
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                                       "compact list index cannot retain an asset catalog"));
        const auto& list = owner_ptr ? *owner_ptr : m_pAccessor();
        auto name = [&] {
            if (f.m_type == ilcpl::type_id<serialization::CBinary>())
                if (auto* document_ptr =
                        serialization::detail::context_execution(c).m_pBinaryDocument)
                    return document_ptr->readResourceNameImpl(s, list.name().m_programmatic, c,
                                                              ctx);
            return serialization::detail::read_string_result(s, std::string{}, f, c, ctx);
        }();
        if (name.encounteredError())
            return CResult<memory::any>::propagateFailure(name);
        std::int32_t id = -1;
        if (!name.value().empty()) {
            const auto found = list.findIdImpl(name.value(), f.m_bHumanReadable, ctx);
            if (found.encounteredError())
                return CResult<memory::any>::propagateFailure(found);
            id = found.value();
        }
        Index index = [&] {
            if constexpr (CONTEXTUAL)
                return Index{id, std::move(owner_ptr)};
            else
                return Index{id};
        }();
        const auto valid = validateImpl(&index, ctx);
        if (valid.encounteredError())
            return CResult<memory::any>::propagateFailure(valid);
        return memory::any(std::move(index));
    }
    const void* capDereference(const void* ptr) const {
        validate(ptr);
        auto index = *static_cast<const Index*>(ptr);
        return index.isNull() ? nullptr : listFor(index).itemAddress(index.value());
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        validate(ptr);
        auto index = *static_cast<const Index*>(ptr);
        if (c.knowledge().m_pAssetContext && !index.isNull() && &listFor(index) != capTargetList(c))
            throw serialization::CLegacyException(
                "named list reference belongs to a different asset catalog");
        std::string name;
        if (!index.isNull()) {
            auto& n = listFor(index).itemName(index.value());
            name = f.m_bHumanReadable ? n.m_human : n.m_programmatic;
        }
        if (f.m_type == ilcpl::type_id<serialization::CBinary>() &&
            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument)
            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument->writeResourceName(
                s, listFor(index).name().m_programmatic, name, c);
        else
            serialization::write_dispatch(static_cast<serialization::ConfiguredFormats*>(nullptr),
                                          f, s, name, c);
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->readImpl(s, ptr, f, c, ctx));
            return;
        }
        auto owner_ptr = c.catalog<List>();
        const auto& list = owner_ptr ? *owner_ptr : m_pAccessor();
        auto name = f.m_type == ilcpl::type_id<serialization::CBinary>() &&
                            lo6rs::serialization::detail::context_execution(c).m_pBinaryDocument
                        ? lo6rs::serialization::detail::context_execution(c)
                              .m_pBinaryDocument->readResourceName(s, list.name().m_programmatic, c)
                        : serialization::read_dispatch<std::string>(
                              static_cast<serialization::ConfiguredFormats*>(nullptr), f, s, c);
        auto index = makeIndex(name.empty() ? -1 : list.findId(name, f.m_bHumanReadable),
                               std::move(owner_ptr));
        validate(&index);
        *static_cast<Index*>(ptr) = index;
    }
};
template <class T, class Tag>
TypedType<CListIndex<Tag>> list_item_type(CList<T, Tag>& (*accessor_ptr)(),
                                          bool nullable_bool = true) {
    return make_type<CListItemType<T, Tag>>(accessor_ptr, nullable_bool);
}
template <class T, class Tag>
TypedType<CContextListIndex<Tag>> contextual_list_item_type(CList<T, Tag>& (*accessor_ptr)(),
                                                            bool nullable_bool = true) {
    return make_type<CListItemType<T, Tag, CContextListIndex<Tag>>>(accessor_ptr, nullable_bool);
}
} // namespace lo6rs
