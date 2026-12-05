/** @file
 * @brief Engine-neutral trusted runtime declaration protocol and publication.
 */
#pragma once
#include <lo6rs/runtime_class.hpp>
#include <lo6rs/scripting.hpp>

namespace lo6rs::scripting {
/// Trusted host policy for authoritative declarations. The data vocabulary is
/// scripting::Value, not an engine-specific object or handle. The host explicitly
/// exposes native bridge factories, semantic type factories and callable lookup.
class CClassDeclarations {
public:
    using CallableResolver = std::function<CSession::Callable(std::string_view)>;

private:
    using PropertyFactory =
        std::function<void(CRuntimeDefinedClass&, CName, CSession&, const std::optional<CValue>&)>;
    std::weak_ptr<CSession> m_pSession;
    CallableResolver m_resolve;
    memory::UnorderedMap<const CClassInfo*, RuntimeClassFactory> m_bases;
    memory::UnorderedMap<std::string, PropertyFactory> m_types;

    static const Array& array(const CValue& value) {
        auto result = std::get_if<Array>(&value);
        if (!result)
            throw std::invalid_argument("expected declaration array");
        return *result;
    }
    static const Array& record(const CValue& value, std::size_t size) {
        auto& result = array(value);
        if (result.size() != size)
            throw std::invalid_argument("invalid declaration record length");
        return result;
    }
    static const std::string& name(const CValue& value) {
        auto result = std::get_if<std::string>(&value);
        if (!result || result->empty() || result->find('\0') != std::string::npos)
            throw std::invalid_argument("expected nonempty declaration name");
        return *result;
    }
    // The wire vocabulary stays positional. Interpret positions here only;
    // the definition builder works with named, borrowed fields. Validate each
    // semantic value at the same stage as before, not in an eager parser.
    struct CClassRecord {
        const CValue &m_programmatic, &m_human, &m_parent, &m_properties, &m_metadata, &m_methods;
    };
    struct CPropertyRecord {
        const CValue &m_programmatic, &m_human, &m_type, &m_initial, &m_metadata;
    };
    struct CMethodRecord {
        const CValue &m_method, &m_callable;
    };
    static CClassRecord class_record(const Array& fields) {
        if (fields.size() != 6)
            throw std::invalid_argument("invalid class declaration length");
        return {fields[0], fields[1], fields[2], fields[3], fields[4], fields[5]};
    }
    static CPropertyRecord property_record(const CValue& entry) {
        const auto& fields = record(entry, 5);
        return {fields[0], fields[1], fields[2], fields[3], fields[4]};
    }
    static CMethodRecord method_record(const CValue& entry) {
        const auto& fields = record(entry, 2);
        return {fields[0], fields[1]};
    }
    static const CClassInfo& parent(std::string_view name) {
        for (auto cls : class_registry())
            if (cls->name().m_programmatic == name)
                return *cls;
        throw std::invalid_argument("unknown declaration parent");
    }
    template <class Add>
    static void metadata(CSession& session, const CValue& data, MetadataTarget target, Add add) {
        for (const auto& entry : array(data)) {
            const auto& pair = record(entry, 2);
            const auto& key = name(pair[0]);
            auto definition = metadata_schema().find(key, target);
            if (!definition)
                throw std::invalid_argument("unknown or inapplicable declaration metadata: " + key);
            add(key, session.decodeValue(*definition->m_pType, pair[1]));
        }
    }

public:
    CClassDeclarations(const std::shared_ptr<CSession>& session, CallableResolver resolver)
        : m_pSession(session), m_resolve(std::move(resolver)) {
        if (!session || !m_resolve)
            throw std::invalid_argument(
                "class declarations require a session and callable resolver");
    }
    void allow_base(const CClassInfo& base, RuntimeClassFactory factory) {
        if (!base.isPublished() || base.recoveryOnly() ||
            dynamic_cast<const CRuntimeDefinedClass*>(&base) || !factory)
            throw std::invalid_argument("expected published native base and bridge factory");
        if (!m_bases.emplace(&base, std::move(factory)).second)
            throw std::invalid_argument("duplicate declaration base");
    }
    void allow_base(const CClassInfo& base) {
        auto factory = base.generatedRuntimeFactory();
        if (!factory && &base == &CObject::staticClassInfo())
            factory = [](const CClassInfo& cls) {
                return std::make_unique<CRuntimeDefinedObject>(cls);
            };
        allow_base(base, std::move(factory));
    }
    // The consumer controls which semantic types and default overrides are
    // permitted. The factory must return a descriptor encoding the requested
    // default (or reject it); ordinary CProperty validation remains in force.
    template <class T>
    void allow_type(std::string key,
                    std::function<TypedType<T>(CSession&, const std::optional<CValue>&)> factory) {
        if (key.empty() || key.find('\0') != std::string::npos || !factory)
            throw std::invalid_argument("invalid declaration type factory");
        if (!m_types
                 .emplace(std::move(key),
                          [factory = std::move(factory)](CRuntimeDefinedClass& cls, CName name,
                                                         CSession& session,
                                                         const std::optional<CValue>& initial) {
                              auto type = factory(session, initial);
                              if (!type)
                                  throw std::invalid_argument("null declaration property type");
                              cls.addRuntimeProperty(std::move(name), std::move(type));
                          })
                 .second)
            throw std::invalid_argument("duplicate declaration type");
    }
    // [programmatic, human, parent, properties, metadata, methods]
    // Property: [programmatic, human, type key, [] or [default], metadata]
    // Metadata: [[key, value], ...]; methods: [[native method, callable key], ...].
    const CClassInfo& define(const Array& declaration) {
        auto session = m_pSession.lock();
        if (!session)
            throw std::runtime_error("class declaration session expired");
        return define_record(*session, declaration);
    }

private:
    void add_properties(CRuntimeDefinedClass& cls, CSession& session, const CValue& properties) {
        for (const auto& entry : array(properties)) {
            const auto property = property_record(entry);
            const auto& key = name(property.m_programmatic);
            const auto& initial = array(property.m_initial);
            if (initial.size() > 1)
                throw std::invalid_argument("expected zero or one property default");
            auto type = m_types.find(name(property.m_type));
            if (type == m_types.end())
                throw std::invalid_argument("property type not exposed");
            type->second(cls, CName{key, name(property.m_human)}, session,
                         initial.empty() ? std::nullopt : std::optional<CValue>(initial.front()));
            metadata(session, property.m_metadata, MetadataTarget::PROPERTY,
                     [&](const auto& k, memory::any value) {
                         cls.addPropertyMetadata(key, k, std::move(value));
                     });
        }
    }
    void add_methods(CRuntimeDefinedClass& cls, const CClassInfo& base, const CValue& methods) {
        for (const auto& entry : array(methods)) {
            const auto method = method_record(entry);
            auto key = name(method.m_method);
            const auto& signature = base.method(key);
            if (!signature.isRuntimeExtensible())
                throw std::invalid_argument("method is not runtime extensible");
            auto callable = m_resolve(name(method.m_callable));
            if (!callable)
                throw std::invalid_argument("empty resolved callable");
            cls.implementMethod(
                key,
                [weak = m_pSession, key, callable = std::move(callable)](
                    CObjectView receiver, const std::vector<memory::any>& args) -> memory::any {
                    auto active = weak.lock();
                    if (!active)
                        throw std::runtime_error("runtime script session expired");
                    const auto& signature = receiver.read().classInfo().method(key);
                    auto token = active->bindReceiver(std::move(receiver));
                    return active->invokeCallable(
                        [&](const Array& values) {
                            Array with_receiver{token};
                            with_receiver.insert(with_receiver.end(), values.begin(), values.end());
                            return callable(with_receiver);
                        },
                        signature.returnType(), signature.parameters(), args);
                });
        }
    }
    const CClassInfo& define_record(CSession& session, const Array& fields) {
        const auto declaration = class_record(fields);
        auto& base = parent(name(declaration.m_parent));
        auto native = &base;
        while (dynamic_cast<const CRuntimeDefinedClass*>(native))
            native = native->parent();
        auto factory = m_bases.find(native);
        if (factory == m_bases.end())
            throw std::invalid_argument("native declaration base not exposed");
        auto bridge = factory->second;
        auto cls = std::make_unique<CRuntimeDefinedClass>(
            CName{name(declaration.m_programmatic), name(declaration.m_human)}, &base);
        metadata(
            session, declaration.m_metadata, MetadataTarget::CLASS_DEFINITION,
            [&](const auto& key, memory::any value) { cls->addMetadata(key, std::move(value)); });
        add_properties(*cls, session, declaration.m_properties);
        add_methods(*cls, base, declaration.m_methods);
        return register_runtime_class(std::move(cls), std::move(bridge));
    }
};
} // namespace lo6rs::scripting
