/** @file
 * @brief Associative collection descriptors and mapped-value editing.
 */
#pragma once
#include <lo6rs/reflection/native_type.hpp>

namespace lo6rs {
template <class M>
class CAssociativeType final : public CCapabilityType<CAssociativeType<M>, CNativeTypeBase<M>> {
    using K = typename M::key_type;
    using V = typename M::mapped_type;
    TypedType<K> m_pKey;
    TypedType<V> m_pMapped;
    static M snapshot(const memory::any& value) {
        auto& native = memory::any_cast<const M&>(value);
        if constexpr (memory::is_pmr_value<M>)
            return M(native, memory::resource());
        else
            return native;
    }
    using Status = CType::OperationResult;
    using BoxedResult = CResult<memory::any>;
    Status checkEntries(const void* ptr, CCallStackDebugContext& ctx, bool replacement_bool) const {
        if (!supportsResultValueOperations())
            return replacement_bool ? CType::requireReadReplacementImpl(ptr, ctx)
                                    : CType::validateImpl(ptr, ctx);
        if (!ptr)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::INVALID_PROPERTY_STORAGE, "null associative storage"));
        std::size_t index = 0;
        for (const auto& [key, value] : *static_cast<const M*>(ptr)) {
            CCallStackDebugContext::CFrame frame(ctx,
                                                 {"associative entry " + std::to_string(index++)});
            {
                CCallStackDebugContext::CFrame field(ctx, {"associative key"});
                auto valid = replacement_bool ? m_pKey->requireReadReplacementImpl(&key, ctx)
                                              : m_pKey->validateImpl(&key, ctx);
                if (valid.encounteredError())
                    return valid;
            }
            CCallStackDebugContext::CFrame field(ctx, {"associative value"});
            auto valid = replacement_bool ? m_pMapped->requireReadReplacementImpl(&value, ctx)
                                          : m_pMapped->validateImpl(&value, ctx);
            if (valid.encounteredError())
                return valid;
        }
        return std::monostate{};
    }
    Status stageRead(std::istream& in, M& next, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const {
        auto status = serialization::detail::read_associative_impl(
            in, f, c, [&](const auto& child) { return m_pKey->readDefaultImpl(in, f, child, ctx); },
            [&](const auto& child) { return m_pMapped->readDefaultImpl(in, f, child, ctx); },
            [&](memory::any key, memory::any value) -> Status {
                auto* key_ptr = memory::any_cast<K>(&key);
                auto* value_ptr = memory::any_cast<V>(&value);
                if (!key_ptr || !value_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                           "wrong decoded associative type"));
                if (next.size() == next.max_size())
                    LO6RS_FAIL(ctx, CError("associative allocation extent exceeded"));
                if (!next.emplace(std::move(*key_ptr), std::move(*value_ptr)).second)
                    LO6RS_FAIL(ctx, CError("duplicate associative key"));
                return std::monostate{};
            },
            ctx);
        if (status.encounteredError())
            return status;
        return validateImpl(&next, ctx);
    }

public:
    CAssociativeType(TypedType<K> key, TypedType<V> mapped)
        : m_pKey(std::move(key)), m_pMapped(std::move(mapped)) {
        if (!m_pKey || !m_pMapped || m_pKey->classAccessor() || m_pKey->elementType() ||
            m_pKey->kind() == TypeKind::REFERENCE || m_pKey->kind() == TypeKind::POINTER ||
            m_pKey->kind() == TypeKind::LIST_ITEM || m_pKey->kind() == TypeKind::OBJECT ||
            m_pKey->kind() == TypeKind::VARIANT)
            throw std::invalid_argument("invalid associative key or mapped descriptor");
    }
    TypeKind kind() const noexcept override {
        return TypeKind::ASSOCIATIVE;
    }
    bool capOrderedKeys() const noexcept {
        return serialization::detail::ordered_associative<M>;
    }
    const CType* capKeyType() const noexcept {
        return m_pKey.get();
    }
    const CType* capMappedType() const noexcept {
        return m_pMapped.get();
    }
    bool equals(const CType& other) const noexcept override {
        auto* map_ptr = object_cast<const CAssociativeType>(&other);
        return map_ptr && m_pKey->equals(*map_ptr->m_pKey) &&
               m_pMapped->equals(*map_ptr->m_pMapped);
    }
    CResult<memory::any> defaultValueImpl(CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<M>::value) {
            if (supportsResultValueOperations()) {
                return memory::any(serialization::detail::make_associative<M>());
            }
        }
        return CType::defaultValueImpl(ctx);
    }
    bool supportsResultValueOperations() const noexcept override {
        return detail::CResultNativeStorage<M>::value && m_pKey->supportsResultValueOperations() &&
               m_pMapped->supportsResultValueOperations();
    }
    bool supportsResultIO(const serialization::CFormat& f,
                          const serialization::CContext& c) const noexcept override {
        return supportsResultValueOperations() &&
               serialization::detail::has_result_sequence(f, c) && m_pKey->supportsResultIO(f, c) &&
               m_pMapped->supportsResultIO(f, c);
    }
    Status validateImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        return checkEntries(ptr, ctx, false);
    }
    Status requireReadReplacementImpl(const void* ptr, CCallStackDebugContext& ctx) const override {
        return checkEntries(ptr, ctx, true);
    }
    Status writeImpl(std::ostream& out, const void* ptr, const serialization::CFormat& f,
                     const serialization::CContext& c, CCallStackDebugContext& ctx) const override {
        if (!supportsResultIO(f, c))
            return CType::writeImpl(out, ptr, f, c, ctx);
        auto valid = validateImpl(ptr, ctx);
        if (valid.encounteredError())
            return valid;
        return serialization::detail::write_associative_impl(
            out, *static_cast<const M*>(ptr), f, c,
            [&](const K& key, const auto& child) {
                return m_pKey->writeImpl(out, &key, f, child, ctx);
            },
            [&](const V& value, const auto& child) {
                return m_pMapped->writeImpl(out, &value, f, child, ctx);
            },
            ctx);
    }
    BoxedResult readDefaultImpl(std::istream& in, const serialization::CFormat& f,
                                const serialization::CContext& c,
                                CCallStackDebugContext& ctx) const override {
        if constexpr (detail::CResultNativeStorage<M>::value) {
            if (supportsResultIO(f, c)) {
                auto next = serialization::detail::make_associative<M>();
                auto status = stageRead(in, next, f, c, ctx);
                if (status.encounteredError())
                    return BoxedResult::propagateFailure(status);
                return memory::any(std::move(next));
            }
        }
        return CType::readDefaultImpl(in, f, c, ctx);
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
        if constexpr (detail::CResultNativeStorage<M>::value) {
            if (supportsResultIO(f, c)) {
                auto replace = requireReadReplacementImpl(ptr, ctx);
                if (replace.encounteredError())
                    return replace;
                auto& target = *static_cast<M*>(ptr);
                M next(target.get_allocator());
                auto status = stageRead(in, next, f, c, ctx);
                if (status.encounteredError())
                    return status;
                target.swap(next);
                return std::monostate{};
            }
        }
        LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                               "associative read not migrated"));
    }
    void requireReadReplacement(const void* ptr) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(requireReadReplacementImpl(ptr, ctx));
            return;
        }
        for (const auto& [key, value] : *static_cast<const M*>(ptr)) {
            m_pKey->requireReadReplacement(&key);
            m_pMapped->requireReadReplacement(&value);
        }
    }
    void validate(const void* ptr) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(validateImpl(ptr, ctx));
            return;
        }
        for (const auto& [key, value] : *static_cast<const M*>(ptr)) {
            m_pKey->validate(&key);
            m_pMapped->validate(&value);
        }
    }
    void capVisitResourceReferences(const void* ptr, const ResourceReferenceVisitor& visit) const {
        for (const auto& [key, value] : *static_cast<const M*>(ptr))
            m_pMapped->visitResourceReferences(&value, visit);
    }
    void capVisitMappedValues(void* ptr, const std::function<void(void*)>& visit) const {
        for (auto& [key, value] : *static_cast<M*>(ptr))
            visit(&value);
    }
    CResult<AssociativeEntries> capEntriesImpl(const memory::any& value,
                                               CCallStackDebugContext& ctx) const {
        using Result = CResult<AssociativeEntries>;
        if (!supportsResultValueOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "legacy associative descriptor"));
        const auto* ptr = memory::any_cast<M>(&value);
        if (!ptr)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed associative type"));
        AssociativeEntries result;
        result.reserve(ptr->size());
        for (auto entry : serialization::detail::sorted_entries(*ptr)) {
            auto key = m_pKey->copyValueImpl(&entry->first, ctx);
            if (key.encounteredError())
                return Result::propagateFailure(key);
            auto mapped = m_pMapped->copyValueImpl(&entry->second, ctx);
            if (mapped.encounteredError())
                return Result::propagateFailure(mapped);
            result.emplace_back(key.value(), mapped.value());
        }
        return result;
    }
    BoxedResult capComposeEntriesImpl(const AssociativeEntries& entries,
                                      CCallStackDebugContext& ctx) const {
        if (!supportsResultValueOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "legacy associative descriptor"));
        auto result = serialization::detail::make_associative<M>();
        std::size_t index = 0;
        for (const auto& [key, value] : entries) {
            CCallStackDebugContext::CFrame frame(
                ctx, {"compose associative entry " + std::to_string(index++)});
            auto key_status = m_pKey->validateBoxedImpl(key, ctx);
            if (key_status.encounteredError())
                return BoxedResult::propagateFailure(key_status);
            auto value_status = m_pMapped->validateBoxedImpl(value, ctx);
            if (value_status.encounteredError())
                return BoxedResult::propagateFailure(value_status);
            if (!result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value))
                     .second)
                LO6RS_FAIL(
                    ctx, CError(ErrorCode::DUPLICATE_ASSOCIATIVE_KEY, "duplicate associative key"));
        }
        return memory::any(std::move(result));
    }
    BoxedResult capMapSetImpl(const memory::any& current, const memory::any& key,
                              const memory::any& value, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"set associative entry"});
        if (!supportsResultValueOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "legacy associative descriptor"));
        if (!memory::any_cast<M>(&current))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed associative type"));
        auto key_status = m_pKey->validateBoxedImpl(key, ctx);
        if (key_status.encounteredError())
            return BoxedResult::propagateFailure(key_status);
        auto value_status = m_pMapped->validateBoxedImpl(value, ctx);
        if (value_status.encounteredError())
            return BoxedResult::propagateFailure(value_status);
        auto result = snapshot(current);
        result.erase(memory::any_cast<const K&>(key));
        result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value));
        auto valid = validateImpl(&result, ctx);
        if (valid.encounteredError())
            return BoxedResult::propagateFailure(valid);
        return memory::any(std::move(result));
    }
    BoxedResult capMapEraseImpl(const memory::any& current, const memory::any& key,
                                CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"erase associative entry"});
        if (!supportsResultValueOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "legacy associative descriptor"));
        if (!memory::any_cast<M>(&current))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed associative type"));
        auto key_status = m_pKey->validateBoxedImpl(key, ctx);
        if (key_status.encounteredError())
            return BoxedResult::propagateFailure(key_status);
        auto result = snapshot(current);
        if (!result.erase(memory::any_cast<const K&>(key)))
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown associative key"));
        auto valid = validateImpl(&result, ctx);
        if (valid.encounteredError())
            return BoxedResult::propagateFailure(valid);
        return memory::any(std::move(result));
    }
    BoxedResult capMapRenameImpl(const memory::any& current, const memory::any& old_key,
                                 const memory::any& new_key, CCallStackDebugContext& ctx) const {
        CCallStackDebugContext::CFrame frame(ctx, {"rename associative key"});
        if (!supportsResultValueOperations())
            LO6RS_FAIL(ctx, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                   "legacy associative descriptor"));
        if (!memory::any_cast<M>(&current))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
                                   "wrong boxed associative type"));
        auto old_status = m_pKey->validateBoxedImpl(old_key, ctx);
        if (old_status.encounteredError())
            return BoxedResult::propagateFailure(old_status);
        auto new_status = m_pKey->validateBoxedImpl(new_key, ctx);
        if (new_status.encounteredError())
            return BoxedResult::propagateFailure(new_status);
        auto result = snapshot(current);
        auto found = result.find(memory::any_cast<const K&>(old_key));
        if (found == result.end())
            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION, "unknown associative key"));
        const auto& replacement = memory::any_cast<const K&>(new_key);
        if (found->first != replacement) {
            if (!result.emplace(replacement, found->second).second)
                LO6RS_FAIL(
                    ctx, CError(ErrorCode::DUPLICATE_ASSOCIATIVE_KEY, "duplicate associative key"));
            result.erase(memory::any_cast<const K&>(old_key));
        }
        auto valid = validateImpl(&result, ctx);
        if (valid.encounteredError())
            return BoxedResult::propagateFailure(valid);
        return memory::any(std::move(result));
    }
    AssociativeEntries capEntries(const memory::any& value) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capEntriesImpl(value, ctx));
        }
        auto& native = memory::any_cast<const M&>(value);
        AssociativeEntries result;
        result.reserve(native.size());
        for (auto entry : serialization::detail::sorted_entries(native))
            result.emplace_back(m_pKey->copyValue(&entry->first),
                                m_pMapped->copyValue(&entry->second));
        return result;
    }
    memory::any capComposeEntries(const AssociativeEntries& entries) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capComposeEntriesImpl(entries, ctx));
        }
        auto result = serialization::detail::make_associative<M>();
        for (auto& [key, value] : entries) {
            m_pKey->validateBoxed(key);
            m_pMapped->validateBoxed(value);
            if (!result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value))
                     .second)
                throw std::invalid_argument("duplicate associative key");
        }
        return memory::any(std::move(result));
    }
    memory::any capMapSet(const memory::any& current, const memory::any& key,
                          const memory::any& value) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capMapSetImpl(current, key, value, ctx));
        }
        m_pKey->validateBoxed(key);
        m_pMapped->validateBoxed(value);
        auto result = snapshot(current);
        // Erase and insert on the staged copy, not the destination. This also
        // avoids bypassing a mapped descriptor's value semantics via assignment.
        result.erase(memory::any_cast<const K&>(key));
        result.emplace(memory::any_cast<const K&>(key), memory::any_cast<const V&>(value));
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any capMapErase(const memory::any& current, const memory::any& key) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capMapEraseImpl(current, key, ctx));
        }
        m_pKey->validateBoxed(key);
        auto result = snapshot(current);
        if (!result.erase(memory::any_cast<const K&>(key)))
            throw std::out_of_range("unknown associative key");
        validate(&result);
        return memory::any(std::move(result));
    }
    memory::any capMapRename(const memory::any& current, const memory::any& old_key,
                             const memory::any& new_key) const {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            return detail::legacy_property_result(capMapRenameImpl(current, old_key, new_key, ctx));
        }
        m_pKey->validateBoxed(old_key);
        m_pKey->validateBoxed(new_key);
        auto result = snapshot(current);
        auto found = result.find(memory::any_cast<const K&>(old_key));
        if (found == result.end())
            throw std::out_of_range("unknown associative key");
        const auto& replacement = memory::any_cast<const K&>(new_key);
        if (found->first != replacement) {
            if (!result.emplace(replacement, found->second).second)
                throw std::invalid_argument("duplicate associative key");
            result.erase(memory::any_cast<const K&>(old_key));
        }
        validate(&result);
        return memory::any(std::move(result));
    }
    void restoreValue(void* ptr, const memory::any& value) const override {
        if (supportsResultValueOperations()) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(this->restoreValueImpl(ptr, value, ctx));
            return;
        }
        auto& target = *static_cast<M*>(ptr);
        M next(memory::any_cast<const M&>(value), target.get_allocator());
        target.swap(next);
    }
    void write(std::ostream& s, const void* ptr, const serialization::CFormat& f,
               const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(writeImpl(s, ptr, f, c, ctx));
            return;
        }
        validate(ptr);
        serialization::detail::write_associative(
            s, *static_cast<const M*>(ptr), f, c,
            [&](const K& key, const auto& child) { m_pKey->write(s, &key, f, child); },
            [&](const V& value, const auto& child) { m_pMapped->write(s, &value, f, child); });
    }
    void read(std::istream& s, void* ptr, const serialization::CFormat& f,
              const serialization::CContext& c) const override {
        if (supportsResultIO(f, c)) {
            CCallStackDebugContext ctx;
            (void)detail::legacy_property_result(readImpl(s, ptr, f, c, ctx));
            return;
        }
        requireReadReplacement(ptr);
        auto& target = *static_cast<M*>(ptr);
        M next(target.get_allocator());
        serialization::detail::read_associative(
            s, f, c,
            [&](const auto& child) {
                return memory::any_cast<K>(m_pKey->readDefault(s, f, child));
            },
            [&](const auto& child) {
                return memory::any_cast<V>(m_pMapped->readDefault(s, f, child));
            },
            [&](K key, V value) { return next.emplace(std::move(key), std::move(value)).second; });
        validate(&next);
        target.swap(next);
    }
};
template <class K, class V, class C = std::less<K>, class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::map<K, V, C, A>>
TypedType<std::map<K, V, C, A>> map_type(TypedType<K> key, TypedType<V> mapped) {
    return make_type<CAssociativeType<std::map<K, V, C, A>>>(std::move(key), std::move(mapped));
}
template <class K, class V, class H = std::hash<K>, class E = std::equal_to<K>,
          class A = std::allocator<std::pair<const K, V>>>
    requires serialization::FullySerializable<std::unordered_map<K, V, H, E, A>>
TypedType<std::unordered_map<K, V, H, E, A>> unordered_map_type(TypedType<K> key,
                                                                TypedType<V> mapped) {
    return make_type<CAssociativeType<std::unordered_map<K, V, H, E, A>>>(std::move(key),
                                                                          std::move(mapped));
}
} // namespace lo6rs
