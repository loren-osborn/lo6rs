#pragma once

#include <ilcpl/native_objects.hpp>
#include <ilcpl/overload.hpp>

namespace ilcpl {

struct CMethodCandidate {
    CMethod m_function;
    std::span<const BoundaryValue> m_trailingDefaults{};
};
struct CConstructorCandidate {
    CConstructor m_function;
    std::span<const BoundaryValue> m_trailingDefaults{};
};

[[nodiscard]] inline COverloadResolution
resolve_method(std::span<const CMethodCandidate> candidates, const CObjectHandle& receiver,
               std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
               std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource_ptr,
        [&](const CMethodCandidate& candidate) -> std::optional<CArgumentMatch> {
            return candidate.m_function.assessReceiver(receiver);
        });
}

[[nodiscard]] inline COverloadResolution
resolve_constructor(std::span<const CConstructorCandidate> candidates,
                    std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                    std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource_ptr,
        [](const CConstructorCandidate&) -> std::optional<CArgumentMatch> { return {}; });
}

namespace class_detail {
template <class Candidate, class Invoke>
CInvocationResult invoke_selected(const COverloadResolution& resolution,
                                  std::span<const Candidate> candidates,
                                  std::span<const BoundaryValue> arguments,
                                  std::pmr::memory_resource* resource_ptr, Invoke&& invoke) {
    if (!resolution)
        return object_call_detail::failure(resolution.m_error);
    const auto& candidate = candidates[*resolution.selected()];
    const auto count = candidate.m_function.signature().m_parameters.size();
    if (count == arguments.size())
        return invoke(candidate.m_function, arguments);
    std::pmr::vector<BoundaryValue> complete(resource_ptr);
    complete.reserve(count);
    for (const auto& value : arguments)
        complete.push_back(overload_detail::copy_value(value, resource_ptr));
    for (auto i = arguments.size(); i < count; ++i)
        complete.push_back(overload_detail::copy_value(
            candidate.m_trailingDefaults[i - (count - candidate.m_trailingDefaults.size())],
            resource_ptr));
    return invoke(candidate.m_function, std::span<const BoundaryValue>(complete));
}
} // namespace class_detail

[[nodiscard]] inline COverloadCallResult
invoke_method(CObjectRegistry& objects, const CObjectHandle& receiver,
              std::span<const CMethodCandidate> candidates,
              std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
              std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    auto resolution = resolve_method(candidates, receiver, arguments, policy, resource_ptr);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource_ptr,
        [&](const CMethod& method, std::span<const BoundaryValue> complete) {
            return method.invoke(objects, receiver, complete, policy, resource_ptr);
        });
    return {std::move(resolution), std::move(result)};
}

[[nodiscard]] inline COverloadCallResult
invoke_constructor(CObjectRegistry& objects, std::span<const CConstructorCandidate> candidates,
                   std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                   std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    auto resolution = resolve_constructor(candidates, arguments, policy, resource_ptr);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource_ptr,
        [&](const CConstructor& constructor, std::span<const BoundaryValue> complete) {
            return constructor.invoke(objects, complete, policy);
        });
    return {std::move(resolution), std::move(result)};
}

struct CNamedMethod {
    std::string_view m_name;
    std::span<const CMethodCandidate> m_overloads;
};
struct CNamedProperty {
    std::string_view m_name;
    CMethod m_getter;
    std::optional<CMethod> m_setter;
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
        const auto valid_method = [](const CMethod& method) {
            const auto receiver = method.receiverType().id();
            return receiver == type_id<T>() || receiver == type_id<const T>() ||
                   ((receiver == type_id<Bases>() || receiver == type_id<const Bases>()) || ...);
        };
        const auto mutable_method = [](const CMethod& method) {
            const auto receiver = method.receiverType().id();
            return receiver == type_id<T>() || ((receiver == type_id<Bases>()) || ...);
        };
        const auto valid_name = [](std::string_view member) {
            return !member.empty() && member != "class";
        };
        for (std::size_t i = 0; i < methods.size(); ++i) {
            const auto& group = methods[i];
            if (!valid_name(group.m_name) || group.m_overloads.empty())
                return {};
            for (std::size_t j = 0; j < i; ++j)
                if (methods[j].m_name == group.m_name)
                    return {};
            for (const auto& candidate : group.m_overloads)
                if (!valid_method(candidate.m_function) ||
                    candidate.m_trailingDefaults.size() >
                        candidate.m_function.signature().m_parameters.size())
                    return {};
        }
        for (std::size_t i = 0; i < properties.size(); ++i) {
            const auto& property = properties[i];
            if (!valid_name(property.m_name) || !valid_method(property.m_getter) ||
                !property.m_getter.signature().m_parameters.empty() ||
                property.m_getter.signature().m_pReturnType->id() == type_id<void>())
                return {};
            if (property.m_setter &&
                (!mutable_method(*property.m_setter) ||
                 property.m_setter->signature().m_parameters.size() != 1 ||
                 property.m_setter->signature().m_pReturnType->id() != type_id<void>()))
                return {};
            for (const auto& method : methods)
                if (method.m_name == property.m_name)
                    return {};
            for (std::size_t j = 0; j < i; ++j)
                if (properties[j].m_name == property.m_name)
                    return {};
        }
        for (const auto& candidate : constructors)
            if (candidate.m_function.signature().m_pReturnType->id() != type_id<T>() ||
                candidate.m_trailingDefaults.size() >
                    candidate.m_function.signature().m_parameters.size())
                return {};
        (types.registerType<Bases>(), ...);
        return CClass(types.registerType<T>(), name, methods, properties, constructors);
    }
    [[nodiscard]] std::string_view name() const noexcept {
        return m_name;
    }
    [[nodiscard]] const CNativeType& type() const noexcept {
        return *m_pType;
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
        return handle && handle.type() == m_pType->id();
    }
    [[nodiscard]] const CNamedMethod* findMethod(std::string_view name) const noexcept {
        for (const auto& group : m_methods)
            if (group.m_name == name)
                return &group;
        return nullptr;
    }
    [[nodiscard]] const CNamedProperty* findProperty(std::string_view name) const noexcept {
        for (const auto& property : m_properties)
            if (property.m_name == name)
                return &property;
        return nullptr;
    }
    [[nodiscard]] CInvocationResult
    construct(CObjectRegistry& objects, std::span<const BoundaryValue> arguments,
              CConversionPolicy policy = {},
              std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        return invoke_constructor(objects, m_constructors, arguments, policy, resource_ptr)
            .m_invocation;
    }
    [[nodiscard]] CInvocationResult
    invoke(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
           std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
           std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (const auto* method_ptr = findMethod(member))
            return invoke_method(objects, receiver, method_ptr->m_overloads, arguments, policy,
                                 resource_ptr)
                .m_invocation;
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }
    [[nodiscard]] CInvocationResult
    read(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
         CConversionPolicy policy = {},
         std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (member == "class")
            return {BoundaryValue{std::pmr::string(m_name, resource_ptr)},
                    InvocationError::NONE,
                    {},
                    ConversionError::NONE};
        if (const auto* property_ptr = findProperty(member))
            return property_ptr->m_getter.invoke(objects, receiver, {}, policy, resource_ptr);
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }
    [[nodiscard]] CInvocationResult
    write(CObjectRegistry& objects, const CObjectHandle& receiver, std::string_view member,
          const BoundaryValue& value, CConversionPolicy policy = {},
          std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::INVALID_RECEIVER);
        if (member == "class")
            return object_call_detail::failure(InvocationError::READ_ONLY_MEMBER);
        if (const auto* property_ptr = findProperty(member)) {
            if (property_ptr->m_setter)
                return property_ptr->m_setter->invoke(objects, receiver,
                                                      std::span<const BoundaryValue>(&value, 1),
                                                      policy, resource_ptr);
            return object_call_detail::failure(InvocationError::READ_ONLY_MEMBER);
        }
        return object_call_detail::failure(InvocationError::UNKNOWN_MEMBER);
    }

private:
    CClass(const CNativeType& type, std::string_view name, std::span<const CNamedMethod> methods,
           std::span<const CNamedProperty> properties,
           std::span<const CConstructorCandidate> constructors) noexcept
        : m_pType(&type), m_name(name), m_methods(methods), m_properties(properties),
          m_constructors(constructors) {}
    const CNativeType* m_pType;
    std::string_view m_name;
    std::span<const CNamedMethod> m_methods;
    std::span<const CNamedProperty> m_properties;
    std::span<const CConstructorCandidate> m_constructors;
};
} // namespace ilcpl
