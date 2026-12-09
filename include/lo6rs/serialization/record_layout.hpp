/** @file
 * @brief Bind ordered structural values to authoritative reflected properties.
 */
#pragma once
#include <lo6rs/detail/property_snapshot.hpp>
#include <lo6rs/serialization/field_selection.hpp>
#include <lo6rs/serialization/record_binding.hpp>
#include <lo6rs/stream/record_layout.hpp>

namespace lo6rs::serialization {
namespace detail {
// Published native/global descriptors are permanent; contextual definitions
// must be retained by every prepared binding that borrows their properties.
inline std::shared_ptr<const CClassInfo> retain_serialization_class(const CClassInfo& cls) {
    if (!cls.isPublished() || cls.inspectionOnly() || cls.recoveryOnly())
        throw CError("serialization layout requires an authoritative published class");
    auto owner_ptr = cls.contextOwner();
    const auto& registered = class_registry();
    if (!owner_ptr && std::find(registered.begin(), registered.end(), &cls) == registered.end())
        throw CError("serialization layout requires an owned class definition");
    return owner_ptr;
}
} // namespace detail

/// Ordered structural layout for one exact reflected class. Supports value-only
/// scalars, strings, blobs, sequences and optionals. Bind every property once.
/// Decode into private storage, validate every value and extent, then publish
/// through the existing property assignment/restore contracts.
class CReflectedRecordLayout {
    struct CRecord {
        const CObject* m_pSource = nullptr;
        memory::UnorderedMap<const CProperty*, memory::any> m_values;
    };

public:
    /// Borrowed read-only view of the complete source or privately decoded record.
    /// Valid only during a derivation or validation callback; do not retain it.
    class CValues {
        const CClassInfo& m_class;
        const CRecord& m_record;
        friend class CReflectedRecordLayout;
        CValues(const CClassInfo& cls, const CRecord& record) : m_class(cls), m_record(record) {}

    public:
        template <class T> const T& get(std::string_view name) const {
            const auto& property = m_class.property(name);
            if (property.type().nativeType() != typeid(T))
                throw CError("reflected record value type mismatch");
            if (m_record.m_pSource)
                return property.get<T>(*m_record.m_pSource);
            return memory::any_cast<const T&>(m_record.m_values.at(&property));
        }
    };

private:
    template <class T> struct CAccess {
        const CProperty* m_pProperty;
        T& operator()(CRecord& record) const {
            auto initial = [] {
                if constexpr (memory::is_pmr_value<T>)
                    return T(memory::resource());
                else
                    return T{};
            }();
            auto entry = record.m_values.try_emplace(m_pProperty, std::move(initial)).first;
            return memory::any_cast<T&>(entry->second);
        }
        const T& operator()(const CRecord& record) const {
            return m_pProperty->get<T>(*record.m_pSource);
        }
    };
    std::shared_ptr<const CClassInfo> m_pOwner;
    const CClassInfo* m_pClass;
    CStreamRecordLayout<CRecord> m_layout;
    memory::Vector<const CProperty*> m_properties;
    memory::Vector<std::function<void(const CValues&)>> m_checks;

    template <class T, class Bind> CReflectedRecordLayout& bind(std::string_view name, Bind action) {
        const auto& property = m_pClass->property(name);
        if (property.readOnly() || !detail::CRecordBinding<T>::matches(property.type()))
            throw CError("unsupported reflected record property binding");
        if (std::find(m_properties.begin(), m_properties.end(), &property) != m_properties.end())
            throw CError("duplicate reflected record property binding");
        m_properties.push_back(&property);
        try {
            action(CAccess<T>{&property});
        } catch (...) {
            m_properties.pop_back();
            throw;
        }
        return *this;
    }
    void validateValues(const CRecord& record) const {
        const CValues values(*m_pClass, record);
        for (const auto& check : m_checks)
            check(values);
    }

    void requireComplete() const {
        if (m_properties.size() != m_pClass->properties().size())
            throw CError("reflected record must bind every property exactly once");
    }
    void requireObject(const CObject& object, const CContext& c) const {
        requireComplete();
        if (&object.classInfo() != m_pClass || object.definitionObject())
            throw CError("reflected record class mismatch");
        if (!c.classVisible(*m_pClass) || c.selectedProfile(*m_pClass))
            throw CError("reflected record requires its authoritative class without a field profile");
        if (object.genericData() || !object.dynamicProperties().empty())
            throw CError("reflected record cannot preserve generic or dynamic properties");
        if (c.hasTraversalServices() || c.hasIdentityBindings() || c.m_observeObjectLayout ||
            c.m_pBinaryDocument || c.m_pStreamValues || c.m_pStreamCollections ||
            c.m_pStreamGraphEnvelope || c.m_pStreamTextSyntax)
            throw CError("reflected record requires a standalone direct operation");
        if (!c.m_maxDepth || m_properties.size() > c.m_maxCollection)
            throw CError("reflected record depth or field limit exceeded");
    }
    void publish(CObject& object, const CRecord& record) const {
        // Validate the complete decoded record before invoking any setter.
        for (auto property_ptr : m_properties)
            property_ptr->type().validateBoxed(record.m_values.at(property_ptr));
        validateValues(record);
        memory::Vector<::lo6rs::detail::CPropertySnapshot> snapshots;
        for (auto property_ptr : m_pClass->properties())
            snapshots.push_back(::lo6rs::detail::CPropertySnapshot::capture(*property_ptr, object));
        auto previous_dynamic_ptr = object.copyDynamicData();
        try {
            for (auto property_ptr : m_properties)
                property_ptr->assign(object, record.m_values.at(property_ptr));
            for (auto property_ptr : m_properties)
                property_ptr->type().validate(property_ptr->address(std::as_const(object)));
            if (object.genericData() || !object.dynamicProperties().empty())
                throw CError("reflected record setter introduced unsupported metadata");
            validateValues(CRecord{&object, {}});
        } catch (...) {
            try {
                for (const auto& snapshot : snapshots)
                    snapshot.restore(object);
                object.replaceGenericData(nullptr);
                object.replaceDynamicData(std::move(previous_dynamic_ptr));
            } catch (...) {
                throw CError("rollback failed: native assignment threw");
            }
            throw;
        }
    }

public:
    explicit CReflectedRecordLayout(const CClassInfo& cls)
        : m_pOwner(detail::retain_serialization_class(cls)), m_pClass(&cls) {
        m_properties.reserve(cls.properties().size());
    }
    const CClassInfo& targetClass() const noexcept { return *m_pClass; }
    /// Bind a supported value by its programmatic property name, not offset or label.
    template <class T>
        requires(detail::CRecordBinding<T>::SUPPORTED)
    CReflectedRecordLayout& value(std::string_view name, CStreamRecordValue<T> codec) {
        return bind<T>(name, [&](auto access) {
            m_layout.value(std::string(name), access, std::move(codec));
        });
    }
    /// Read temporary metadata or derive it from the complete source on write.
    /// The derivation receives a borrowed typed view, not a mutable CObject.
    template <class T, class Derive>
    CReflectedRecordLayout& local(std::string name, CStreamRecordLocal<T> key,
                                  CStreamRecordValue<T> codec, Derive derive) {
        static_assert(std::same_as<std::invoke_result_t<const Derive&, const CValues&>, T>);
        m_layout.local(std::move(name), std::move(key), std::move(codec),
            [cls_ptr = m_pClass, derive = std::move(derive)](const CRecord& record) {
                const CValues values(*cls_ptr, record);
                return std::invoke(derive, values);
            });
        return *this;
    }
    /// Select a reflected property's representation using a declared earlier local.
    template <class Local, class Factory,
              class T = typename std::invoke_result_t<const Factory&, const Local&>::Value>
        requires(detail::CRecordBinding<T>::SUPPORTED)
    CReflectedRecordLayout& valueFrom(std::string_view name, CStreamRecordLocal<Local> key,
                                      Factory factory) {
        return bind<T>(name, [&](auto access) {
            m_layout.valueFrom(std::string(name), access, std::move(key), std::move(factory));
        });
    }
    /// Add a complete-record invariant. Throw to reject the semantic values.
    /// Runs before encoding, before any read setter, and after assignment to
    /// verify that managed setters did not violate the invariant.
    CReflectedRecordLayout& checkValues(std::function<void(const CValues&)> check) {
        if (!check)
            throw CError("missing reflected record validation callback");
        m_checks.push_back(std::move(check));
        return *this;
    }
    /// A physical marker has no corresponding semantic property.
    template <std::integral T>
    CReflectedRecordLayout& constant(std::string name, T expected,
                                     std::shared_ptr<const CStreamIntegerCodec> codec_ptr) {
        m_layout.constant(std::move(name), expected, std::move(codec_ptr));
        return *this;
    }
    /// Validate completeness and snapshot the builder, retaining descriptor ownership.
    std::shared_ptr<const CReflectedRecordLayout> prepare() const {
        requireComplete();
        return memory::make_shared<CReflectedRecordLayout>(*this);
    }
    std::string encodeObject(const CObject& object, const CContext& c = {}) const {
        requireObject(object, c);
        for (auto property_ptr : m_properties)
            property_ptr->type().validate(property_ptr->address(object));
        const CRecord record{&object, {}};
        validateValues(record);
        return m_layout.encode(record, c);
    }
    /// Read exactly the supplied byte extent, leaving following bytes untouched.
    /// On failure registered state is restored; arbitrary setter side effects
    /// and consumed input cannot be rolled back.
    void readObject(std::istream& in, std::size_t size, CObject& object,
                    const CContext& c = {}) const {
        if (size > c.m_maxGraphBytes || !in)
            throw CError("reflected record input exceeds byte budget or is unreadable");
        detail::CAssetReadScope scope(c);
        auto options = scope.options();
        requireObject(object, options);
        options.m_maxGraphBytes = size;
        detail::CLimitedInput bounded(in.rdbuf(), size);
        std::istream source(&bounded);
        auto record = m_layout.readPrefix(source, options);
        if (!source || bounded.remaining())
            throw CError("reflected record extent mismatch");
        publish(object, record);
        scope.commit();
    }
};
} // namespace lo6rs::serialization
