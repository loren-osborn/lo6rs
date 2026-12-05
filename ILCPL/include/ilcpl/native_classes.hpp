#pragma once

#include <ilcpl/native_objects.hpp>
#include <ilcpl/overload.hpp>

namespace ilcpl {

struct MethodCandidate {
    CMethod function;
    std::span<const BoundaryValue> trailing_defaults{};
};
struct ConstructorCandidate {
    CConstructor function;
    std::span<const BoundaryValue> trailing_defaults{};
};

[[nodiscard]] inline OverloadResolution
resolve_method(std::span<const MethodCandidate> candidates, const ObjectHandle& receiver,
               std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
               std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource,
        [&](const MethodCandidate& candidate) -> std::optional<ArgumentMatch> {
            return candidate.function.assess_receiver(receiver);
        });
}

[[nodiscard]] inline OverloadResolution
resolve_constructor(std::span<const ConstructorCandidate> candidates,
                    std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
                    std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource,
        [](const ConstructorCandidate&) -> std::optional<ArgumentMatch> { return {}; });
}

namespace class_detail {
template <class Candidate, class Invoke>
InvocationResult invoke_selected(const OverloadResolution& resolution,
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

[[nodiscard]] inline OverloadCallResult
invoke_method(ObjectRegistry& objects, const ObjectHandle& receiver,
              std::span<const MethodCandidate> candidates, std::span<const BoundaryValue> arguments,
              ConversionPolicy policy = {},
              std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    auto resolution = resolve_method(candidates, receiver, arguments, policy, resource);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource,
        [&](const CMethod& method, std::span<const BoundaryValue> complete) {
            return method.invoke(objects, receiver, complete, policy, resource);
        });
    return {std::move(resolution), std::move(result)};
}

[[nodiscard]] inline OverloadCallResult
invoke_constructor(ObjectRegistry& objects, std::span<const ConstructorCandidate> candidates,
                   std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
                   std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    auto resolution = resolve_constructor(candidates, arguments, policy, resource);
    auto result = class_detail::invoke_selected(
        resolution, candidates, arguments, resource,
        [&](const CConstructor& constructor, std::span<const BoundaryValue> complete) {
            return constructor.invoke(objects, complete, policy);
        });
    return {std::move(resolution), std::move(result)};
}

struct NamedMethod {
    std::string_view name;
    std::span<const MethodCandidate> overloads;
};
struct NamedProperty {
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
    bind(TypeCatalog& types, std::string_view name, std::span<const NamedMethod> methods,
         std::span<const NamedProperty> properties,
         std::span<const ConstructorCandidate> constructors = {}) {
        static_assert(std::is_class_v<T> && std::is_same_v<T, std::remove_cv_t<T>>);
        if (name.empty())
            return {};
        const auto valid_method = [](const CMethod& method) {
            const auto receiver = method.receiver_type().id();
            return receiver == type_id<T>() || receiver == type_id<const T>() ||
                   ((receiver == type_id<Bases>() || receiver == type_id<const Bases>()) || ...);
        };
        const auto mutable_method = [](const CMethod& method) {
            const auto receiver = method.receiver_type().id();
            return receiver == type_id<T>() || ((receiver == type_id<Bases>()) || ...);
        };
        const auto valid_name = [](std::string_view member) {
            return !member.empty() && member != "class";
        };
        for (std::size_t i = 0; i < methods.size(); ++i) {
            const auto& group = methods[i];
            if (!valid_name(group.name) || group.overloads.empty())
                return {};
            for (std::size_t j = 0; j < i; ++j)
                if (methods[j].name == group.name)
                    return {};
            for (const auto& candidate : group.overloads)
                if (!valid_method(candidate.function) ||
                    candidate.trailing_defaults.size() >
                        candidate.function.signature().parameters.size())
                    return {};
        }
        for (std::size_t i = 0; i < properties.size(); ++i) {
            const auto& property = properties[i];
            if (!valid_name(property.name) || !valid_method(property.getter) ||
                !property.getter.signature().parameters.empty() ||
                property.getter.signature().return_type->id() == type_id<void>())
                return {};
            if (property.setter &&
                (!mutable_method(*property.setter) ||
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
        (types.register_type<Bases>(), ...);
        return CClass(types.register_type<T>(), name, methods, properties, constructors);
    }
    [[nodiscard]] std::string_view name() const noexcept {
        return name_;
    }
    [[nodiscard]] const CNativeType& type() const noexcept {
        return *type_;
    }
    [[nodiscard]] std::span<const NamedMethod> methods() const noexcept {
        return methods_;
    }
    [[nodiscard]] std::span<const NamedProperty> properties() const noexcept {
        return properties_;
    }
    [[nodiscard]] std::span<const ConstructorCandidate> constructors() const noexcept {
        return constructors_;
    }
    [[nodiscard]] bool matches(const ObjectHandle& handle) const noexcept {
        return handle && handle.type() == type_->id();
    }
    [[nodiscard]] const NamedMethod* find_method(std::string_view name) const noexcept {
        for (const auto& group : methods_)
            if (group.name == name)
                return &group;
        return nullptr;
    }
    [[nodiscard]] const NamedProperty* find_property(std::string_view name) const noexcept {
        for (const auto& property : properties_)
            if (property.name == name)
                return &property;
        return nullptr;
    }
    [[nodiscard]] InvocationResult
    construct(ObjectRegistry& objects, std::span<const BoundaryValue> arguments,
              ConversionPolicy policy = {},
              std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        return invoke_constructor(objects, constructors_, arguments, policy, resource).invocation;
    }
    [[nodiscard]] InvocationResult
    invoke(ObjectRegistry& objects, const ObjectHandle& receiver, std::string_view member,
           std::span<const BoundaryValue> arguments, ConversionPolicy policy = {},
           std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::invalid_receiver);
        if (const auto* method = find_method(member))
            return invoke_method(objects, receiver, method->overloads, arguments, policy, resource)
                .invocation;
        return object_call_detail::failure(InvocationError::unknown_member);
    }
    [[nodiscard]] InvocationResult
    read(ObjectRegistry& objects, const ObjectHandle& receiver, std::string_view member,
         ConversionPolicy policy = {},
         std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::invalid_receiver);
        if (member == "class")
            return {BoundaryValue{std::pmr::string(name_, resource)},
                    InvocationError::none,
                    {},
                    ConversionError::none};
        if (const auto* property = find_property(member))
            return property->getter.invoke(objects, receiver, {}, policy, resource);
        return object_call_detail::failure(InvocationError::unknown_member);
    }
    [[nodiscard]] InvocationResult
    write(ObjectRegistry& objects, const ObjectHandle& receiver, std::string_view member,
          const BoundaryValue& value, ConversionPolicy policy = {},
          std::pmr::memory_resource* resource = std::pmr::get_default_resource()) const {
        if (!matches(receiver))
            return object_call_detail::failure(InvocationError::invalid_receiver);
        if (member == "class")
            return object_call_detail::failure(InvocationError::read_only_member);
        if (const auto* property = find_property(member)) {
            if (property->setter)
                return property->setter->invoke(
                    objects, receiver, std::span<const BoundaryValue>(&value, 1), policy, resource);
            return object_call_detail::failure(InvocationError::read_only_member);
        }
        return object_call_detail::failure(InvocationError::unknown_member);
    }

private:
    CClass(const CNativeType& type, std::string_view name, std::span<const NamedMethod> methods,
           std::span<const NamedProperty> properties,
           std::span<const ConstructorCandidate> constructors) noexcept
        : type_(&type), name_(name), methods_(methods), properties_(properties),
          constructors_(constructors) {}
    const CNativeType* type_;
    std::string_view name_;
    std::span<const NamedMethod> methods_;
    std::span<const NamedProperty> properties_;
    std::span<const ConstructorCandidate> constructors_;
};
} // namespace ilcpl
