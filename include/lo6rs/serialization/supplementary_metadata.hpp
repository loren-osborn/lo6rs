/** @file
 * @brief Separate typed dynamic-property carrier for fixed structural records.
 */
#pragma once
#include <lo6rs/serialization/dynamic_fields.hpp>
#include <lo6rs/serialization/record_binding.hpp>
#include <lo6rs/detail/bounded_stream.hpp>
#include <compare>
#include <map>
#include <sstream>

namespace lo6rs::serialization {
/// Two independent extents. The primary extent is the existing record grammar.
/// The supplementary extent uses the explicitly chosen carrier grammar.
struct CSupplementedRecord {
    std::string m_primary;
    std::string m_supplementary;
};
namespace detail {
struct CSupplementaryStep {
    std::string m_field;
    std::optional<std::size_t> m_index;
    auto operator<=>(const CSupplementaryStep&) const = default;
};
using SupplementaryPath = memory::Vector<CSupplementaryStep>;

// An operation-owned inventory. A missing path means an empty bag, not a
// request to retain metadata from the previous destination. Paths are relative
// to an exact structural record, never live addresses or graph identities.
class CSupplementaryInventory {
    struct CEntry {
        std::string m_class;
        CDynamicPropertyBag m_bag;
    };
    memory::Map<SupplementaryPath, CEntry> m_entries;
    std::size_t m_totalValues = 0;
    std::size_t m_totalSteps = 0;

    using Status = CResult<std::monostate>;
    static Status requireTypeImpl(const CType& type, CCallStackDebugContext& ctx) {
        if (!record_unowned_type(type) || type.hasCapability<CResourceTraversalCapability>() ||
            !(type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING ||
              type.kind() == TypeKind::ENUMERATION ||
              (type.kind() == TypeKind::VALUE &&
               (type.nativeType() == ilcpl::type_id<std::string>() ||
                type.nativeType() == ilcpl::type_id<bool>()))))
            LO6RS_FAIL(ctx,
                       CError("supplementary metadata requires a scalar or native string value"));
        return std::monostate{};
    }
    static Status requireStringImpl(std::string_view value, const CContext& c,
                                    CCallStackDebugContext& ctx) {
        if (value.size() > c.limits().m_maxString)
            LO6RS_FAIL(ctx, CError("supplementary metadata string limit exceeded"));
        return std::monostate{};
    }
    static Status requireBagImpl(const CDynamicPropertyBag& bag, const CContext& c,
                                 CCallStackDebugContext& ctx) {
        const auto* schema_ptr = dynamic_property_schema();
        for (const auto& entry : bag.entries()) {
            const auto* type_ptr = schema_ptr ? schema_ptr->find(entry.m_tag) : nullptr;
            if (!type_ptr || type_ptr->m_pType != entry.m_value.descriptor())
                LO6RS_FAIL(
                    ctx, CError("supplementary metadata requires its registered type definition"));
            if (auto valid = requireTypeImpl(entry.m_value.type(), ctx); valid.encounteredError())
                return valid;
            if (auto valid = requireStringImpl(entry.m_key, c, ctx); valid.encounteredError())
                return valid;
            if (auto valid = requireStringImpl(entry.m_tag, c, ctx); valid.encounteredError())
                return valid;
            if (entry.m_value.type().nativeType() == ilcpl::type_id<std::string>()) {
                if (auto valid = requireStringImpl(
                        *static_cast<const std::string*>(entry.m_value.address()), c, ctx);
                    valid.encounteredError())
                    return valid;
            }
            if (auto valid = entry.m_value.type().validateImpl(entry.m_value.address(), ctx);
                valid.encounteredError())
                return valid;
        }
        return std::monostate{};
    }
    Status insertImpl(SupplementaryPath path, std::string cls, CDynamicPropertyBag bag,
                      const CContext& c, CCallStackDebugContext& ctx) {
        if (bag.empty() || m_entries.size() >= c.limits().m_maxCollection ||
            path.size() >= c.limits().m_maxDepth || m_totalSteps > c.limits().m_maxCollection ||
            path.size() > c.limits().m_maxCollection - m_totalSteps ||
            m_totalValues > c.limits().m_maxCollection ||
            bag.entries().size() > c.limits().m_maxCollection - m_totalValues)
            LO6RS_FAIL(ctx, CError("supplementary metadata inventory limit or empty entry"));
        if (auto valid = requireStringImpl(cls, c, ctx); valid.encounteredError())
            return valid;
        for (const auto& step : path) {
            if (auto valid = requireStringImpl(step.m_field, c, ctx); valid.encounteredError())
                return valid;
            if (step.m_field.empty() ||
                (step.m_index && *step.m_index >= c.limits().m_maxCollection))
                LO6RS_FAIL(ctx, CError("invalid supplementary metadata location"));
        }
        if (auto valid = requireBagImpl(bag, c, ctx); valid.encounteredError())
            return valid;
        const auto steps = path.size(), values = bag.entries().size();
        if (!m_entries.emplace(std::move(path), CEntry{std::move(cls), std::move(bag)}).second)
            LO6RS_FAIL(ctx, CError("duplicate supplementary metadata location"));
        m_totalSteps += steps;
        m_totalValues += values;
        return std::monostate{};
    }

public:
    Status collectImpl(const SupplementaryPath& path, const CObject& object, const CContext& c,
                       CCallStackDebugContext& ctx) {
        if (object.dynamicProperties().empty())
            return std::monostate{};
        for (const auto& value : object.dynamicProperties())
            if (declared_property_name(object.GetClassInfo(), value.m_key))
                LO6RS_FAIL(ctx, CError("supplementary metadata collides with a declared property"));
        auto bag = object.dynamicSnapshotImpl(ctx);
        if (bag.encounteredError())
            return Status::propagateFailure(bag);
        return insertImpl(path, std::string(object.GetClassInfo().name().m_programmatic),
                          lo6rs::detail::take_fresh_success(std::move(bag)), c, ctx);
    }
    CResult<CDynamicPropertyBag> takeImpl(const SupplementaryPath& path, const CClassInfo& cls,
                                          CCallStackDebugContext& ctx) {
        auto entry = m_entries.find(path);
        if (entry == m_entries.end())
            return CDynamicPropertyBag{};
        if (std::string_view(entry->second.m_class) != std::string_view(cls.name().m_programmatic))
            LO6RS_FAIL(ctx, CError("supplementary metadata class mismatch"));
        for (const auto& value : entry->second.m_bag.entries())
            if (declared_property_name(cls, value.m_key))
                LO6RS_FAIL(ctx, CError("supplementary metadata collides with a declared property"));
        auto bag = std::move(entry->second.m_bag);
        m_entries.erase(entry);
        return bag;
    }
    Status requireConsumedImpl(CCallStackDebugContext& ctx) const {
        if (!m_entries.empty())
            LO6RS_FAIL(ctx, CError("unresolved supplementary metadata location"));
        return std::monostate{};
    }
    template <class F>
    CResult<std::string> encodeImpl(const CContext& c, std::size_t budget,
                                    CCallStackDebugContext& ctx) const {
        using Result = CResult<std::string>;
        std::stringbuf buffer;
        CLimitedOutput limited(&buffer, budget);
        std::ostream out(&limited);
        auto count = [&](std::size_t n) { return F::sequenceBeginWriteImpl(out, n, ctx); };
        auto text = [&](std::string_view v) { return F::stringWriteImpl(out, v, ctx); };
        if (auto status = count(m_entries.size()); status.encounteredError())
            return Result::propagateFailure(status);
        for (const auto& [path, entry] : m_entries) {
            if (auto status = count(path.size()); status.encounteredError())
                return Result::propagateFailure(status);
            for (const auto& step : path) {
                if (auto status = text(step.m_field); status.encounteredError())
                    return Result::propagateFailure(status);
                if (auto status =
                        F::template scalarWriteImpl<bool>(out, step.m_index.has_value(), ctx);
                    status.encounteredError())
                    return Result::propagateFailure(status);
                if (step.m_index)
                    if (auto status = count(*step.m_index); status.encounteredError())
                        return Result::propagateFailure(status);
            }
            if (auto status = text(entry.m_class); status.encounteredError())
                return Result::propagateFailure(status);
            memory::Vector<const CDynamicProperty*> sorted;
            for (const auto& value : entry.m_bag.entries())
                sorted.push_back(&value);
            std::sort(sorted.begin(), sorted.end(),
                      [](auto a, auto b) { return a->m_key < b->m_key; });
            if (auto status = count(sorted.size()); status.encounteredError())
                return Result::propagateFailure(status);
            for (const auto* value_ptr : sorted) {
                if (auto status = text(value_ptr->m_key); status.encounteredError())
                    return Result::propagateFailure(status);
                if (auto status = text(value_ptr->m_tag); status.encounteredError())
                    return Result::propagateFailure(status);
                auto written = value_ptr->m_value.type().writeImpl(
                    out, value_ptr->m_value.address(), format<F>(), c, ctx);
                if (written.encounteredError())
                    return Result::propagateFailure(written);
            }
        }
        if (!out)
            LO6RS_FAIL(ctx, CError("supplementary metadata output exceeds byte budget"));
        return buffer.str();
    }
    template <class F>
    static CResult<CSupplementaryInventory>
    decodeImpl(std::istream& in, std::size_t size, const CContext& c, CCallStackDebugContext& ctx) {
        using Result = CResult<CSupplementaryInventory>;
        CLimitedInput limited(in.rdbuf(), size);
        std::istream source(&limited);
        CSupplementaryInventory result;
        auto count = [&] { return F::sequenceBeginReadImpl(source, ctx); };
        auto text = [&] {
            return F::stringReadIntoImpl(source, c.limits().m_maxString, std::string{}, ctx);
        };
        auto records = count();
        if (records.encounteredError())
            return Result::propagateFailure(records);
        if (records.value() > c.limits().m_maxCollection)
            LO6RS_FAIL(ctx, CError("supplementary metadata record limit exceeded"));
        for (std::size_t i = 0; i < records.value(); ++i) {
            auto length = count();
            if (length.encounteredError())
                return Result::propagateFailure(length);
            if (length.value() >= c.limits().m_maxDepth ||
                length.value() > c.limits().m_maxCollection - result.m_totalSteps)
                LO6RS_FAIL(ctx, CError("supplementary metadata path limit exceeded"));
            SupplementaryPath path;
            for (std::size_t j = 0; j < length.value(); ++j) {
                auto name = text();
                if (name.encounteredError())
                    return Result::propagateFailure(name);
                auto indexed = F::template scalarReadImpl<bool>(source, ctx);
                if (indexed.encounteredError())
                    return Result::propagateFailure(indexed);
                std::optional<std::size_t> index;
                if (indexed.value()) {
                    auto read_index = count();
                    if (read_index.encounteredError())
                        return Result::propagateFailure(read_index);
                    index = read_index.value();
                }
                path.push_back({name.value(), index});
            }
            auto cls = text();
            if (cls.encounteredError())
                return Result::propagateFailure(cls);
            auto values = count();
            if (values.encounteredError())
                return Result::propagateFailure(values);
            if (!values.value() ||
                values.value() > c.limits().m_maxCollection - result.m_totalValues)
                LO6RS_FAIL(ctx, CError("supplementary metadata value limit exceeded"));
            CDynamicPropertyBag bag;
            const auto* schema_ptr = dynamic_property_schema();
            for (std::size_t j = 0; j < values.value(); ++j) {
                auto key = text();
                if (key.encounteredError())
                    return Result::propagateFailure(key);
                auto tag = text();
                if (tag.encounteredError())
                    return Result::propagateFailure(tag);
                const auto* type_ptr = schema_ptr ? schema_ptr->find(tag.value()) : nullptr;
                if (!type_ptr)
                    LO6RS_FAIL(ctx, CError("unregistered supplementary metadata type"));
                if (auto valid = requireTypeImpl(*type_ptr->m_pType, ctx); valid.encounteredError())
                    return Result::propagateFailure(valid);
                auto value = type_ptr->m_pType->readDefaultImpl(source, format<F>(), c, ctx);
                if (value.encounteredError())
                    return Result::propagateFailure(value);
                auto added = bag.addImpl(key.value(), tag.value(), value.value(), ctx);
                if (added.encounteredError())
                    return Result::propagateFailure(added);
            }
            auto inserted = result.insertImpl(std::move(path), cls.value(), std::move(bag), c, ctx);
            if (inserted.encounteredError())
                return Result::propagateFailure(inserted);
        }
        if (!source || limited.remaining())
            LO6RS_FAIL(ctx, CError("supplementary metadata extent mismatch"));
        return result;
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    void collect(const SupplementaryPath& path, const CObject& object, const CContext& c) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(collectImpl(path, object, c, ctx));
    }
    /// @exceptionsonly
    CDynamicPropertyBag take(const SupplementaryPath& path, const CClassInfo& cls) {
        CCallStackDebugContext ctx;
        return legacy_result_value(takeImpl(path, cls, ctx));
    }
    /// @exceptionsonly
    void requireConsumed() const {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(requireConsumedImpl(ctx));
    }
    /// @exceptionsonly
    template <class F> std::string encode(const CContext& c, std::size_t budget) const {
        CCallStackDebugContext ctx;
        return legacy_result_value(encodeImpl<F>(c, budget, ctx));
    }
    /// @exceptionsonly
    template <class F>
    static CSupplementaryInventory decode(std::istream& in, std::size_t size, const CContext& c) {
        CCallStackDebugContext ctx;
        return legacy_result_value(decodeImpl<F>(in, size, c, ctx));
    }
#endif
};
} // namespace detail
} // namespace lo6rs::serialization
