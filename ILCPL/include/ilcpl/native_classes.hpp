#pragma once

#include <ilcpl/native_objects.hpp>
#include <ilcpl/overload.hpp>

namespace ilcpl {

struct CMethodCandidate {
    CMethod function;
    std::span<const BoundaryValue> trailing_defaults{};
};
struct CConstructorCandidate {
    CConstructor function;
    std::span<const BoundaryValue> trailing_defaults{};
};

[[nodiscard]] inline COverloadResolution
resolve_method(std::span<const CMethodCandidate> candidates, const CObjectHandle& receiver,
               std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
               std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource,
        [&](const CMethodCandidate& candidate) -> std::optional<CArgumentMatch> {
            return candidate.function.assessReceiver(receiver);
        });
}

[[nodiscard]] inline COverloadResolution
resolve_constructor(std::span<const CConstructorCandidate> candidates,
                    std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                    std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource,
        [](const CConstructorCandidate&) -> std::optional<CArgumentMatch> { return {}; });
}

namespace class_detail {
template <class Candidate, class Invoke>
CInvocationResult invoke_selected(const COverloadResolution& resolution,
                                 std::span<const Candidate> candidates,
                                 std::span<const BoundaryValue> arguments,
                                 std::pmr::memory_resource* resource, Invoke&& invoke) {
    if (!resolution)
        return object_call_detail::failure(resolution.error);
    const auto& candidate = candidates[*resolution.selected()];
    const auto count = candidate.function.signature().parameters.size();
    if (count == arguments.size())
        return invoke(candidate.function, arguments);
    std::pmr::vector<BoundaryValue> complete(resource);
    complete.reserve(count);
    for (const auto& value : arguments)
        complete.push_back(overload_detail::copy_value(value, resource));
    for (auto i = arguments.size(); i < count; ++i)
        complete.push_back(overload_detail::copy_value(
            candidate.trailing_defaults[i - (count - candidate.trailing_defaults.size())],
            resource));
    return invoke(candidate.function, std::span<const BoundaryValue>(complete));
}
} // namespace class_detail

[[nodiscard]] inline COverloadCallResult
invoke_method(CObjectRegistry& objects, const CObjectHandle& receiver,
              std::span<const CMethodCandidate> candidates, std::span<const BoundaryValue> arguments,
              CConversionPolicy policy = {},
              std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    auto resolution = resolve_method(candidates, receiver, arguments, policy, resource);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource,
        [&](const CMethod& method, std::span<const BoundaryValue> complete) {
            return method.invoke(objects, receiver, complete, policy, resource);
        });
    return {std::move(resolution), std::move(result)};
}

[[nodiscard]] inline COverloadCallResult
invoke_constructor(CObjectRegistry& objects, std::span<const CConstructorCandidate> candidates,
                   std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                   std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    auto resolution = resolve_constructor(candidates, arguments, policy, resource);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource,
        [&](const CConstructor& constructor, std::span<const BoundaryValue> complete) {
            return constructor.invoke(objects, complete, policy);
        });
    return {std::move(resolution), std::move(result)};
}

struct CNamedMethod {
    std::string_view name;
    std::span<const CMethodCandidate> overloads;
};
struct CNamedProperty {
    std::string_view name;
    CMethod getter;
    std::optional<CMethod> setter;
};

/// Non-owning immutable exposed interface. The application must retain its
/// names, member arrays, overload arrays and default values for its lifetime.
/// This is not a serialization descriptor and imposes no naming conventions.
class CClass {
public:
    template <class T, class... Bases>
        requires(object_detail::PublicBase<T, Bases> && ...)
    [[nodiscard]] static std::optional<CClass>
    bind(CTypeCatalog& types, std::string_view name, std::span<const CNamedMethod> methods,
         std::span<const CNamedProperty> properties,
         std::span<const CConstructorCandidate> constructors = {}) {
        static_assert(std::is_class_v<T> && std::is_same_v<T, std::remove_cv_t<T>>);
        if (name.empty())
            return {};
        const auto validMethod = [](const CMethod& method) {
            const auto receiver = method.receiverType().id();
            return receiver == type_id<T>() || receiver == type_id<const T>() ||
                   ((receiver == type_id<Bases>() || receiver == type_id<const Bases>()) || ...);
        };
        const auto mutableMethod = [](const CMethod& method) {
            const auto receiver = method.receiverType().id();
            return receiver == type_id<T>() || ((receiver == type_id<Bases>()) || ...);
        };
        const auto validName = [](std::string_view member) {
            return !member.empty() && member != "class";
        };
        for (std::size_t i = 0; i < methods.size(); ++i) {
            const auto& group = methods[i];
            if (!validName(group.name) || group.overloads.empty())
                return {};
            for (std::size_t j = 0; j < i; ++j)
                if (methods[j].name == group.name)
                    return {};
            for (const auto& candidate : group.overloads)
                if (!validMethod(candidate.function) ||
                    candidate.trailing_defaults.size() >
                        candidate.function.signature().parameters.size())
                    return {};
        }
        for (std::size_t i = 0; i < properties.size(); ++i) {
            const auto& property = properties[i];
            if (!validName(property.name) || !validMethod(property.getter) ||
                !property.getter.signature().parameters.empty() ||
                property.getter.signature().return_type->id() == type_id<void>())
                return {};
            if (property.setter &&
                (!mutableMethod(*property.setter) ||
                 property.setter->signature().parameters.size() != 1 ||
                 property.setter->signature().return_type->id() != type_id<void>()))
                return {};
            for (const auto& method : methods)
                if (method.name == property.name)
                    return {};
            for (std::size_t j = 0; j < i; ++j)
                if (properties[j].name == property.name)
                    return {};
        }
        for (const auto& candidate : constructors)
            if (candidate.function.signature().return_type->id() != type_id<T>() ||
                candidate.trailing_defaults.size() >
                    candidate.function.signature().parameters.size())
                return {};
        (types.registerType<Bases>(), ...);
        return CClass(types.registerType<T>(), name, methods, properties, constructors);
    }
    [[nodiscard]] std::string_view name() const noexcept {
        return m_name;
    }
    [[nodiscard]] const CNativeType& type() const noexcept {
        return *m_type;
    }
    [[nodiscard]] std::span<const CNamedMethod> methods() const noexcept {
        return m_methods;
    }
    [[nodiscard]] std::span<const CNamedProperty> properties() const noexcept {
        return m_properties;
    }
    [[nodiscard]] std::span<const CConstructorCandidate> constructors() const noexcept {
        return m_constructors;
    }
    [[nodiscard]] bool matches(const CObjectHandle& handle) const noexcept {
        return handle && handle.type() == m_type->id();
    }
    [[nodiscard]] const CNamedMethod* findMethod(std::string_view name) const noexcept {
        for (const auto& group : m_methods)
            if (group.name == name)
                return &group;
        return nullptr;
    }
    [[nodiscard]] const CNamedProperty* findProperty(std::string_view name) const noexcept {
        for (const auto& property : m_properties)
            if (property.name == name)
                return &property;
        return nullptr;
    }
    [[nodiscard]] CInvocationResult
    construct(CObjectRegistry& objects, std::span<const BoundaryValue> arguments,
              CConversionPolicy policy = {},
              std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_constructor(objects, m_constructors, arguments, policy, resource).invocation;
    }
    [[nodiscard]] CInvocationResult
    invoke(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
           std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
           std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (const auto* method = findMethod(member))
            return invoke_method(objects, receiver, method->overloads, arguments, policy, resource)
                .invocation;
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }
    [[nodiscard]] CInvocationResult
    read(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
         CConversionPolicy policy = {},
         std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (member == "class")
            return {BoundaryValue{std::pmr::string(m_name, resource)},
                    InvocationError::NONE,
                    {},
                    ConversionError::NONE};
        if (const auto* property = findProperty(member))
            return property->getter.invoke(objects, receiver, {}, policy, resource);
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }
    [[nodiscard]] CInvocationResult
    write(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
          const BoundaryValue& value, CConversionPolicy policy = {},
          std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (member == "class")
            return object_call_detail::failure(InvocationError::READ_ONLY_MEMBER);
        if (const auto* property = findProperty(member)) {
            if (property->setter)
                return property->setter->invoke(
                    objects, receiver, std::span<const BoundaryValue>(&value, 1), policy, resource);
            return object_call_detail::failure(InvocationError::READ_ONLY_MEMBER);
        }
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }

private:
    CClass(const CNativeType& type, std::string_view name, std::span<const CNamedMethod> methods,
           std::span<const CNamedProperty> properties,
           std::span<const CConstructorCandidate> constructors) noexcept
        : m_type(&type), m_name(name), m_methods(methods), m_properties(properties),
          m_constructors(constructors) {}
    const CNativeType* m_type;
    std::string_view m_name;
    std::span<const CNamedMethod> m_methods;
    std::span<const CNamedProperty> m_properties;
    std::span<const CConstructorCandidate> m_constructors;
};
} // namespace ilcpl
