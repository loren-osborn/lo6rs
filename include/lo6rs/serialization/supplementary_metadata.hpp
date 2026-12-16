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

    static void requireType(const CType& type) {
        if (!record_unowned_type(type) || type.hasCapability<CResourceTraversalCapability>() ||
            !(type.kind() == TypeKind::INTEGER || type.kind() == TypeKind::FLOATING ||
              type.kind() == TypeKind::ENUMERATION ||
              (type.kind() == TypeKind::VALUE &&
               (type.nativeType() == ilcpl::type_id<std::string>() ||
                type.nativeType() == ilcpl::type_id<bool>()))))
            throw CLegacyException(
                "supplementary metadata requires a scalar or native string value");
    }
    static void requireString(std::string_view value, const CContext& c) {
        if (value.size() > c.limits().m_maxString)
            throw CLegacyException("supplementary metadata string limit exceeded");
    }
    static void requireBag(const CDynamicPropertyBag& bag, const CContext& c) {
        const auto* schema_ptr = dynamic_property_schema();
        for (const auto& entry : bag.entries()) {
            const auto* type_ptr = schema_ptr ? schema_ptr->find(entry.m_tag) : nullptr;
            if (!type_ptr || type_ptr->m_pType != entry.m_value.descriptor())
                throw CLegacyException(
                    "supplementary metadata requires its registered type definition");
            requireType(entry.m_value.type());
            requireString(entry.m_key, c);
            requireString(entry.m_tag, c);
            if (entry.m_value.type().nativeType() == ilcpl::type_id<std::string>())
                requireString(entry.m_value.get<std::string>(), c);
            entry.m_value.type().validate(entry.m_value.address());
        }
    }
    void insert(SupplementaryPath path, std::string cls, CDynamicPropertyBag bag,
                const CContext& c) {
        if (bag.empty() || m_entries.size() >= c.limits().m_maxCollection ||
            path.size() >= c.limits().m_maxDepth ||
            path.size() > c.limits().m_maxCollection - m_totalSteps ||
            bag.entries().size() > c.limits().m_maxCollection - m_totalValues)
            throw CLegacyException("supplementary metadata inventory limit or empty entry");
        requireString(cls, c);
        for (const auto& step : path) {
            requireString(step.m_field, c);
            if (step.m_field.empty() ||
                (step.m_index && *step.m_index >= c.limits().m_maxCollection))
                throw CLegacyException("invalid supplementary metadata location");
        }
        requireBag(bag, c);
        m_totalSteps += path.size();
        m_totalValues += bag.entries().size();
        if (!m_entries.emplace(std::move(path), CEntry{std::move(cls), std::move(bag)}).second)
            throw CLegacyException("duplicate supplementary metadata location");
    }

public:
    void collect(const SupplementaryPath& path, const CObject& object, const CContext& c) {
        if (object.dynamicProperties().empty())
            return;
        for (const auto& value : object.dynamicProperties())
            if (declared_property_name(object.GetClassInfo(), value.m_key))
                throw CLegacyException("supplementary metadata collides with a declared property");
        insert(path, std::string(object.GetClassInfo().name().m_programmatic),
               object.dynamicSnapshot(), c);
    }
    CDynamicPropertyBag take(const SupplementaryPath& path, const CClassInfo& cls) {
        auto entry = m_entries.find(path);
        if (entry == m_entries.end())
            return {};
        if (std::string_view(entry->second.m_class) != std::string_view(cls.name().m_programmatic))
            throw CLegacyException("supplementary metadata class mismatch");
        for (const auto& value : entry->second.m_bag.entries())
            if (declared_property_name(cls, value.m_key))
                throw CLegacyException("supplementary metadata collides with a declared property");
        auto bag = std::move(entry->second.m_bag);
        m_entries.erase(entry);
        return bag;
    }
    void requireConsumed() const {
        if (!m_entries.empty())
            throw CLegacyException("unresolved supplementary metadata location");
    }
    template <class F> std::string encode(const CContext& c, std::size_t budget) const {
        std::stringbuf buffer;
        CLimitedOutput limited(&buffer, budget);
        std::ostream out(&limited);
        F::sequenceBeginWrite(out, m_entries.size());
        for (const auto& [path, entry] : m_entries) {
            F::sequenceBeginWrite(out, path.size());
            for (const auto& step : path) {
                F::stringWrite(out, step.m_field);
                F::template scalarWrite<bool>(out, step.m_index.has_value());
                if (step.m_index)
                    F::sequenceBeginWrite(out, *step.m_index);
            }
            F::stringWrite(out, entry.m_class);
            const auto& entries = entry.m_bag.entries();
            memory::Vector<const CDynamicProperty*> sorted;
            for (const auto& value : entries)
                sorted.push_back(&value);
            std::sort(sorted.begin(), sorted.end(),
                      [](auto a, auto b) { return a->m_key < b->m_key; });
            F::sequenceBeginWrite(out, sorted.size());
            for (const auto* value_ptr : sorted) {
                F::stringWrite(out, value_ptr->m_key);
                F::stringWrite(out, value_ptr->m_tag);
                value_ptr->m_value.type().write(out, value_ptr->m_value.address(), format<F>(), c);
            }
        }
        if (!out)
            throw CLegacyException("supplementary metadata output exceeds byte budget");
        return buffer.str();
    }
    template <class F>
    static CSupplementaryInventory decode(std::istream& in, std::size_t size, const CContext& c) {
        CLimitedInput limited(in.rdbuf(), size);
        std::istream source(&limited);
        CSupplementaryInventory result;
        const auto count = F::sequenceBeginRead(source);
        if (count > c.limits().m_maxCollection)
            throw CLegacyException("supplementary metadata record limit exceeded");
        for (std::size_t i = 0; i < count; ++i) {
            const auto length = F::sequenceBeginRead(source);
            if (length >= c.limits().m_maxDepth ||
                length > c.limits().m_maxCollection - result.m_totalSteps)
                throw CLegacyException("supplementary metadata path limit exceeded");
            SupplementaryPath path;
            for (std::size_t j = 0; j < length; ++j) {
                auto name = F::stringRead(source, c.limits().m_maxString);
                std::optional<std::size_t> index;
                if (F::template scalarRead<bool>(source))
                    index = F::sequenceBeginRead(source);
                path.push_back({std::move(name), index});
            }
            auto cls = F::stringRead(source, c.limits().m_maxString);
            const auto values = F::sequenceBeginRead(source);
            if (!values || values > c.limits().m_maxCollection - result.m_totalValues)
                throw CLegacyException("supplementary metadata value limit exceeded");
            CDynamicPropertyBag bag;
            const auto* schema_ptr = dynamic_property_schema();
            for (std::size_t j = 0; j < values; ++j) {
                auto key = F::stringRead(source, c.limits().m_maxString);
                auto tag = F::stringRead(source, c.limits().m_maxString);
                const auto* type_ptr = schema_ptr ? schema_ptr->find(tag) : nullptr;
                if (!type_ptr)
                    throw CLegacyException("unregistered supplementary metadata type");
                requireType(*type_ptr->m_pType);
                try {
                    bag.add(key, tag, type_ptr->m_pType->readDefault(source, format<F>(), c));
                } catch (const std::out_of_range& error) {
                    throw CLegacyException("invalid supplementary metadata value: " +
                                           std::string(error.what()));
                } catch (const std::invalid_argument& error) {
                    throw CLegacyException("invalid supplementary metadata value: " +
                                           std::string(error.what()));
                }
            }
            result.insert(std::move(path), std::move(cls), std::move(bag), c);
        }
        if (!source || limited.remaining())
            throw CLegacyException("supplementary metadata extent mismatch");
        return result;
    }
};
} // namespace detail
} // namespace lo6rs::serialization
