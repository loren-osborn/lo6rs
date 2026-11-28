#pragma once

namespace lo6rs {
// A synchronous, engine-neutral implementation of a reflected value signature.
// A const native signature always supplies a read-only receiver view.
using RuntimeMethod = std::function<std::any(ObjectView, const std::vector<std::any>&)>;

// Authoritative class layout, distinct from graph-scoped inferred definitions.
class CRuntimeDefinedClass final : public CClassInfo {
    struct MethodBinding {
        const CMethod* signature;
        RuntimeMethod implementation;
    };
    memory::Vector<MethodBinding> implementations_;

    const RuntimeMethod* find_implementation(const CMethod& signature) const noexcept {
        for (const CClassInfo* cls = this; cls; cls = cls->parent()) {
            auto* runtime = dynamic_cast<const CRuntimeDefinedClass*>(cls);
            if (!runtime)
                break;
            for (const auto& binding : runtime->implementations_)
                if (binding.signature == &signature)
                    return &binding.implementation;
        }
        return nullptr;
    }

    friend std::any dispatch_runtime_method(ObjectView, std::string_view,
                                            const std::vector<std::any>&);
    void validate_runtime_definition() const override {
        // Native override contracts cannot be shadowed with a new reflected
        // signature by an authoritative runtime layout.
        if (parent())
            for (const auto* method : parent()->methods())
                if (method->is_runtime_extensible() &&
                    &this->method(method->name().programmatic) != method)
                    throw std::invalid_argument("runtime class shadows native override contract");
        for (const auto* method : methods())
            if (method->requires_runtime_implementation() && !find_implementation(*method))
                throw std::invalid_argument("missing required runtime method: " +
                                            std::string(method->name().programmatic));
    }
    void validate_runtime_instance(CObject& object) const override {
        if (!dynamic_cast<detail::RuntimePropertyAccess*>(&object))
            throw std::logic_error("runtime class factory requires a runtime-defined bridge");
        for (auto property : properties())
            if (property->is_runtime())
                (void)property->address(object);
    }

public:
    using CClassInfo::add_runtime_property;
    using CClassInfo::CClassInfo;
    CRuntimeDefinedClass(const CRuntimeDefinedClass&) = delete;
    CRuntimeDefinedClass& operator=(const CRuntimeDefinedClass&) = delete;

    // The native bridge may explicitly choose a base implementation when an
    // optional override is absent. Unknown reflected names still throw.
    bool has_runtime_implementation(std::string_view name) const {
        return find_implementation(method(name)) != nullptr;
    }

    // Only an already-published parent can supply the native signature. A
    // runtime definition can override an inherited implementation, not its ABI.
    void implement_method(std::string_view name, RuntimeMethod implementation) {
        if (is_published())
            throw std::logic_error("class definition already published");
        if (!implementation || !parent() || !parent()->is_published())
            throw std::invalid_argument("runtime method requires a callback and published parent");
        const auto& signature = parent()->method(name);
        if (!signature.is_runtime_extensible() || &method(name) != &signature)
            throw std::invalid_argument("method is not runtime extensible");
        for (const auto& binding : implementations_)
            if (binding.signature == &signature)
                throw std::invalid_argument("duplicate runtime method implementation");
        implementations_.push_back({&signature, std::move(implementation)});
    }
};

// A native bridge explicitly calls this from its virtual override. Do not
// call the reflected member itself here: that would re-enter the override.
inline std::any dispatch_runtime_method(ObjectView receiver, std::string_view name,
                                        const std::vector<std::any>& arguments = {}) {
    const auto& object = receiver.read();
    auto* cls = dynamic_cast<const CRuntimeDefinedClass*>(&object.class_info());
    if (!cls || !cls->is_published())
        throw std::invalid_argument("runtime method requires an authoritative runtime object");
    const auto& signature = cls->method(name);
    if (!signature.is_runtime_extensible())
        throw std::invalid_argument("method is not runtime extensible");
    if (!signature.is_const() && receiver.read_only())
        throw std::invalid_argument("nonconst runtime method on const receiver");
    const auto* implementation = cls->find_implementation(signature);
    if (!implementation)
        throw std::logic_error("runtime method implementation unavailable");
    const auto& params = signature.parameters();
    if (arguments.size() < signature.required_parameters() || arguments.size() > params.size())
        throw std::invalid_argument("wrong runtime method argument count");
    std::vector<std::any> values;
    values.reserve(params.size());
    for (std::size_t i = 0; i < params.size(); ++i) {
        const auto& value = i < arguments.size() ? arguments[i] : *params[i].default_value;
        params[i].type->validate_boxed(value);
        values.push_back(params[i].type->copy_boxed(value));
    }
    auto result = (*implementation)(signature.is_const() ? ObjectView(object) : receiver, values);
    if (signature.return_type().kind() == TypeKind::void_type) {
        if (result.has_value())
            throw std::invalid_argument("void runtime method returned a value");
        return {};
    }
    signature.return_type().validate_boxed(result);
    return result;
}

// One compiled bridge can represent multiple authoritative class definitions.
// The application implements any pure virtual methods of Base in its bridge.
// Every instance has the same native layout, with independent runtime slots.
template <class Base> class CRuntimeDefined : public Base, public detail::RuntimePropertyAccess {
    static_assert(std::derived_from<Base, CObject>);
    static_assert(!std::derived_from<Base, detail::RuntimePropertyAccess>);
    struct Slot {
        const CProperty* property;
        RuntimeValue value;
    };
    const CRuntimeDefinedClass* descriptor_;
    memory::Vector<Slot> slots_;

    static const CRuntimeDefinedClass& check_definition(const CClassInfo& info) {
        auto* runtime = dynamic_cast<const CRuntimeDefinedClass*>(&info);
        if (!runtime || !info.is_published())
            throw std::invalid_argument("runtime bridge requires a published runtime class");
        const CClassInfo* native = runtime;
        while (dynamic_cast<const CRuntimeDefinedClass*>(native))
            native = native->parent();
        if (native != &Base::static_class_info())
            throw std::invalid_argument("runtime bridge has an incompatible native base");
        return *runtime;
    }
    const Slot& slot(const CProperty& property) const {
        for (const auto& value : slots_)
            if (value.property == &property)
                return value;
        throw std::invalid_argument("runtime property does not belong to object layout");
    }
    void* runtime_address(const CProperty& property) override {
        // The native value is owned by this non-const instance. Ordinary
        // CProperty assignment/restore uses the descriptor's native contract.
        return const_cast<void*>(slot(property).value.address());
    }
    const void* runtime_address(const CProperty& property) const override {
        return slot(property).value.address();
    }

public:
    explicit CRuntimeDefined(const CClassInfo& info) : descriptor_(&check_definition(info)) {
        auto layout = descriptor_->properties();
        slots_.reserve(static_cast<std::size_t>(
            std::count_if(layout.begin(), layout.end(), [](auto p) { return p->is_runtime(); })));
        for (auto p : layout)
            if (p->is_runtime())
                slots_.push_back({p, RuntimeValue(p->type_descriptor())});
    }
    CRuntimeDefined(const CRuntimeDefined& other)
        : Base(other), descriptor_(other.descriptor_), slots_(other.slots_) {}
    CRuntimeDefined& operator=(const CRuntimeDefined& other) {
        if (this != &other) {
            if (descriptor_ != other.descriptor_)
                throw std::invalid_argument("cannot assign different runtime class layouts");
            auto next = other.slots_;
            Base::operator=(other);
            slots_.swap(next);
        }
        return *this;
    }
    const CClassInfo& class_info() const final {
        return *descriptor_;
    }
};
using CRuntimeDefinedObject = CRuntimeDefined<CObject>;
namespace detail {
// The existing engine-neutral dispatch boundary supports copied value
// signatures, not references or noexcept/ref-qualified virtual methods.
template <class> struct GeneratedSignature : std::false_type {};
template <class C, class R, class... A>
struct GeneratedSignature<R (C::*)(A...)>
    : std::bool_constant<!std::is_reference_v<R> && (!std::is_reference_v<A> && ...)> {};
template <class C, class R, class... A>
struct GeneratedSignature<R (C::*)(A...) const> : GeneratedSignature<R (C::*)(A...)> {};
inline bool has_generated_implementation(const CObject& object, std::string_view key) {
    return dynamic_cast<const CRuntimeDefinedClass&>(object.class_info())
        .has_runtime_implementation(key);
}
template <class R>
R invoke_generated(ObjectView receiver, std::string_view key, const std::vector<std::any>& args) {
    static_assert(!std::is_reference_v<R>, "generated methods require value results");
    if constexpr (std::is_void_v<R>)
        (void)dispatch_runtime_method(receiver, key, args);
    else
        return std::any_cast<R>(dispatch_runtime_method(receiver, key, args));
}
// A header-visible method contract supplies actual named C++ overrides, not
// merely runtime descriptors. Unlisted classes contribute no template layer.
// The base chain composes each contract once, starting with the least-derived
// native type. All layers use the final native base for qualified fallback.
template <class Declaring> struct GeneratedMethodContract {
    static constexpr bool present = false;
    static void register_methods(CClassInfo*) {}
    static bool contains(std::string_view) {
        return false;
    }
    template <class Native, class Parent> using Unknown = Parent;
    template <class Native, class Parent> using Runtime = Parent;
};
template <class Native, class Current = Native> struct GeneratedBridgeLayers {
    using Previous = GeneratedBridgeLayers<Native, typename Current::lo6rs_parent>;
    using Contract = GeneratedMethodContract<Current>;
    static constexpr bool present = Contract::present || Previous::present;
    using Unknown = typename Contract::template Unknown<Native, typename Previous::Unknown>;
    using Runtime = typename Contract::template Runtime<Native, typename Previous::Runtime>;
    static bool contains(std::string_view key) {
        return Contract::contains(key) || Previous::contains(key);
    }
};
template <class Native> struct GeneratedBridgeLayers<Native, CObject> {
    static constexpr bool present = false;
    using Unknown = Native;
    using Runtime = CRuntimeDefined<Native>;
    static bool contains(std::string_view) {
        return false;
    }
};
template <class Unknown, class Runtime, class Native>
void install_method_bridges(CClassInfo& builder, std::initializer_list<std::string_view> keys) {
    static_assert(!std::is_abstract_v<Unknown> && !std::is_abstract_v<Runtime>,
                  "generated bridge missing a native abstract method");
    // Check the complete effective contract even if construction is unavailable.
    for (auto method : builder.methods()) {
        const auto& key = method->name().programmatic;
        const bool covered = std::find(keys.begin(), keys.end(), key) != keys.end() ||
                             GeneratedBridgeLayers<Native>::contains(key);
        if (method->is_runtime_extensible() && !covered)
            throw std::invalid_argument("generated bridge missing inherited method: " +
                                        std::string(key));
        if (covered && !method->is_runtime_extensible())
            throw std::invalid_argument("native method shadows generated runtime override: " +
                                        std::string(key));
    }
    static_assert(
        std::default_initializable<Unknown>,
        "automatic native bridge requires a compatible unknown factory; declare custom bridges");
    static_assert(
        std::constructible_from<Runtime, const CClassInfo&>,
        "automatic native bridge requires a compatible runtime factory; declare custom bridges");
    builder.set_generated_bridges(
        +[]() -> std::unique_ptr<CObject> { return std::make_unique<Unknown>(); },
        [](const CClassInfo& info) -> std::unique_ptr<CObject> {
            return std::make_unique<Runtime>(info);
        });
}
template <class Native> void install_default_bridges(CClassInfo& builder) {
    if constexpr (Native::lo6rs_bridge_contract == NativeBridgeContract::custom) {
        static_assert(!std::is_final_v<Native>, "final class cannot supply derived native bridges");
        // Refer directly to the exceptional factory symbol; ordinary consumers
        // need no extra declaration, but a custom promise must be fulfilled.
        builder.set_generated_bridges(&Native::lo6rs_make_custom_unknown, {});
    } else if constexpr (Native::lo6rs_bridge_contract == NativeBridgeContract::automatic &&
                         !std::is_final_v<Native>) {
        using Layers = GeneratedBridgeLayers<Native>;
        if constexpr (Layers::present) {
            struct CUnknown_Internal final : Layers::Unknown {};
            using RuntimeParent = typename Layers::Runtime;
            struct CRuntimeDefined_Internal final : RuntimeParent {
                using RuntimeParent::RuntimeParent;
            };
            install_method_bridges<CUnknown_Internal, CRuntimeDefined_Internal, Native>(builder,
                                                                                        {});
        } else {
            static_assert(!std::is_abstract_v<Native> && std::default_initializable<Native>,
                          "automatic native bridge requires a compatible unknown factory; supply a "
                          "method list or declare custom bridges");
            if constexpr (!std::is_abstract_v<Native> && std::default_initializable<Native>) {
                struct CUnknown_Internal final : Native {};
                install_method_bridges<CUnknown_Internal, CRuntimeDefined<Native>, Native>(builder,
                                                                                           {});
            }
        }
    }
}
inline const CClassInfo& native_runtime_base(const CClassInfo& cls) {
    auto* native = &cls;
    while (dynamic_cast<const CRuntimeDefinedClass*>(native)) {
        native = native->parent();
        if (!native)
            throw std::invalid_argument("runtime class requires a native base");
    }
    return *native;
}
} // namespace detail
// A generated native bridge is selected by the authoritative definition's
// native base. Publishing a definition is still an explicit host operation.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info) {
    if (!info || !info->parent())
        throw std::invalid_argument("runtime class requires a descriptor and parent");
    const auto& native = detail::native_runtime_base(*info->parent());
    auto factory = native.generated_runtime_factory();
    if (!factory && &native == &CObject::static_class_info())
        factory = [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefinedObject>(cls);
        };
    if (!factory)
        throw std::invalid_argument("native class has no generated runtime bridge");
    return register_runtime_class(std::move(info), std::move(factory));
}
} // namespace lo6rs
