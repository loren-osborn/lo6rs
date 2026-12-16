#pragma once
#include <ilcpl/callables.hpp>

namespace lo6rs {
// A synchronous, engine-neutral implementation of a reflected value signature.
// A const native signature always supplies a read-only receiver view.
using RuntimeMethod = std::function<memory::any(CObjectView, const std::vector<memory::any>&)>;

// Authoritative class layout, distinct from graph-scoped inferred definitions.
class CRuntimeDefinedClass final : public CClassInfo {
    using RetainedRuntimeMethod =
        ilcpl::CAdaptedCallable<memory::any(CObjectView, const std::vector<memory::any>&)>;
    struct CMethodBinding {
        const CMethod* m_pSignature;
        RetainedRuntimeMethod m_implementation;
    };
    memory::Vector<CMethodBinding> m_implementations;

    const RetainedRuntimeMethod* findImplementation(const CMethod& signature) const noexcept {
        for (const CClassInfo* cls_ptr = this; cls_ptr; cls_ptr = cls_ptr->parent()) {
            auto* runtime_ptr = object_cast<const CRuntimeDefinedClass>(cls_ptr);
            if (!runtime_ptr)
                break;
            for (const auto& binding : runtime_ptr->m_implementations)
                if (binding.m_pSignature == &signature)
                    return &binding.m_implementation;
        }
        return nullptr;
    }

    friend memory::any dispatch_runtime_method(CObjectView, std::string_view,
                                               const std::vector<memory::any>&);
    CResult<std::monostate>
    validateRuntimeDefinitionImpl(CCallStackDebugContext& ctx) const override {
        // Native override contracts cannot be shadowed with a new reflected
        // signature by an authoritative runtime layout.
        if (parent())
            for (const auto* method_ptr : parent()->methods()) {
                if (!method_ptr->isRuntimeExtensible())
                    continue;
                const auto group = methodOverloads(method_ptr->name().m_programmatic);
                if (group.size() != 1 || group.front() != method_ptr)
                    LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                           "runtime class shadows native override contract"));
            }
        for (const auto* method_ptr : methods())
            if (method_ptr->requiresRuntimeImplementation() && !findImplementation(*method_ptr))
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "missing required runtime method: " +
                                           std::string(method_ptr->name().m_programmatic)));
        return std::monostate{};
    }
    CResult<std::monostate>
    validateRuntimeInstanceImpl(CObject& object, CCallStackDebugContext& ctx) const override {
        if (!detail::CObjectCastAccess::runtimeProperties(object))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
                                   "runtime class factory requires a runtime-defined bridge"));
        for (auto property_ptr : properties()) {
            if (!property_ptr->isRuntime())
                continue;
            const auto address = property_ptr->addressImpl(object, ctx);
            if (address.encounteredError())
                return CResult<std::monostate>::propagateFailure(address);
        }
        return std::monostate{};
    }

public:
    LO6RS_DECLARE_NATIVE_CAST(CRuntimeDefinedClass, CClassInfo);
    using CClassInfo::addRuntimeProperty;
    using CClassInfo::tryAddRuntimeProperty;
    using CClassInfo::addRuntimePropertyImpl;
    using CClassInfo::CClassInfo;
    CRuntimeDefinedClass(const CRuntimeDefinedClass&) = delete;
    CRuntimeDefinedClass& operator=(const CRuntimeDefinedClass&) = delete;

    // The native bridge may explicitly choose a base implementation when an
    // optional override is absent. Unknown reflected names still throw.
    bool hasRuntimeImplementation(const CMethod& signature) const noexcept {
        return findImplementation(signature) != nullptr;
    }
    bool hasRuntimeImplementation(std::string_view name) const {
        return hasRuntimeImplementation(method(name));
    }

    // Only an already-published parent can supply the native signature. A
    // runtime definition can override an inherited implementation, not its ABI.
    void implementMethod(std::string_view name, RuntimeMethod implementation) {
        if (isPublished())
            throw std::logic_error("class definition already published");
        if (!implementation || !parent() || !parent()->isPublished())
            throw std::invalid_argument("runtime method requires a callback and published parent");
        const auto& signature = parent()->method(name);
        if (!signature.isRuntimeExtensible() || &method(name) != &signature)
            throw std::invalid_argument("method is not runtime extensible");
        for (const auto& binding : m_implementations)
            if (binding.m_pSignature == &signature)
                throw std::invalid_argument("duplicate runtime method implementation");
        auto retained = RetainedRuntimeMethod::bind(std::move(implementation), memory::resource());
        if (!retained)
            throw std::overflow_error("runtime callable identity exhausted");
        m_implementations.push_back({&signature, std::move(*retained)});
    }
};

// A native bridge explicitly calls this from its virtual override. Do not
// call the reflected member itself here: that would re-enter the override.
inline memory::any dispatch_runtime_method(CObjectView receiver, std::string_view name,
                                           const std::vector<memory::any>& arguments = {}) {
    const auto& object = receiver.read();
    auto* cls_ptr = object_cast<const CRuntimeDefinedClass>(&object.GetClassInfo());
    if (!cls_ptr || !cls_ptr->isPublished())
        throw std::invalid_argument("runtime method requires an authoritative runtime object");
    const auto& signature = cls_ptr->method(name);
    if (!signature.isRuntimeExtensible())
        throw std::invalid_argument("method is not runtime extensible");
    if (!signature.isConst() && receiver.readOnly())
        throw std::invalid_argument("nonconst runtime method on const receiver");
    const auto* implementation_ptr = cls_ptr->findImplementation(signature);
    if (!implementation_ptr)
        throw std::logic_error("runtime method implementation unavailable");
    const auto& params = signature.parameters();
    if (arguments.size() < signature.requiredParameters() || arguments.size() > params.size())
        throw std::invalid_argument("wrong runtime method argument count");
    std::vector<memory::any> values;
    values.reserve(params.size());
    for (std::size_t i = 0; i < params.size(); ++i) {
        const auto& value = i < arguments.size() ? arguments[i] : *params[i].m_defaultValue;
        if (params[i].m_pType) {
            params[i].m_pType->validateBoxed(value);
            values.push_back(params[i].m_pType->copyBoxed(value));
        } else
            values.push_back(params[i].m_pNativeValue->m_pCopyBoxed(value));
    }
    auto result =
        (*implementation_ptr)(signature.isConst() ? CObjectView(object) : receiver, values);
    if (!signature.semanticReturnType())
        return signature.nativeResult().m_pCopyBoxed(result);
    if (signature.returnType().kind() == TypeKind::VOID_TYPE) {
        if (result.has_value())
            throw std::invalid_argument("void runtime method returned a value");
        return {};
    }
    signature.returnType().validateBoxed(result);
    return result;
}

// One compiled bridge can represent multiple authoritative class definitions.
// The application implements any pure virtual methods of Base in its bridge.
// Every instance has the same native layout, with independent runtime slots.
template <class Base> class CRuntimeDefined : public Base, public detail::CRuntimePropertyAccess {
    static_assert(std::derived_from<Base, CObject>);
    static_assert(!std::derived_from<Base, detail::CRuntimePropertyAccess>);
    struct CSlot {
        const CProperty* m_pProperty;
        CRuntimeValue m_value;
    };
    const CRuntimeDefinedClass* m_pDescriptor;
    memory::Vector<CSlot> m_slots;

    static const CRuntimeDefinedClass& checkDefinition(const CClassInfo& info) {
        auto* runtime_ptr = object_cast<const CRuntimeDefinedClass>(&info);
        if (!runtime_ptr || !info.isPublished())
            throw std::invalid_argument("runtime bridge requires a published runtime class");
        const CClassInfo* native_ptr = runtime_ptr;
        while (object_cast<const CRuntimeDefinedClass>(native_ptr))
            native_ptr = native_ptr->parent();
        if (native_ptr != &Base::GetStaticClassInfo())
            throw std::invalid_argument("runtime bridge has an incompatible native base");
        return *runtime_ptr;
    }
    CResult<const void*> runtimeAddressImpl(const CProperty& property,
                                            CCallStackDebugContext& ctx) const override {
        for (const auto& slot : m_slots)
            if (slot.m_pProperty == &property)
                return slot.m_value.addressImpl(ctx);
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_PROPERTY_STORAGE,
                               "runtime property does not belong to object layout"));
    }
    CResult<void*> runtimeAddressImpl(const CProperty& property,
                                      CCallStackDebugContext& ctx) override {
        // The native value belongs to this non-const instance. Return the
        // same checked address as the const slot lookup, without a second path.
        auto storage = std::as_const(*this).runtimeAddressImpl(property, ctx);
        if (storage.encounteredError())
            return CResult<void*>::propagateFailure(storage);
        return const_cast<void*>(storage.value());
    }

protected:
    const void* nativeAddress(detail::CNativeClassId type) const noexcept override {
        if (type == detail::native_class_id<CRuntimeDefined>())
            return this;
        return Base::nativeAddress(type);
    }
    const detail::CRuntimePropertyAccess* runtimePropertyAccess() const noexcept override {
        return this;
    }

public:
    using Lo6rsNativeCastSelf = CRuntimeDefined;
    explicit CRuntimeDefined(const CClassInfo& info) : m_pDescriptor(&checkDefinition(info)) {
        this->retainContextClass(m_pDescriptor->contextOwner());
        auto layout = m_pDescriptor->properties();
        m_slots.reserve(static_cast<std::size_t>(
            std::count_if(layout.begin(), layout.end(), [](auto p) { return p->isRuntime(); })));
        for (auto property_ptr : layout)
            if (property_ptr->isRuntime())
                m_slots.push_back({property_ptr, CRuntimeValue(property_ptr->typeDescriptor())});
    }
    CRuntimeDefined(const CRuntimeDefined& other)
        : Base(other), m_pDescriptor(other.m_pDescriptor), m_slots(other.m_slots) {}
    CRuntimeDefined& operator=(const CRuntimeDefined& other) {
        if (this != &other) {
            if (m_pDescriptor != other.m_pDescriptor)
                throw std::invalid_argument("cannot assign different runtime class layouts");
            auto next = other.m_slots;
            Base::operator=(other);
            m_slots.swap(next);
        }
        return *this;
    }
    detail::CNativeClassId nativeExactClass() const noexcept override {
        return detail::native_class_id<CRuntimeDefined>();
    }
    const CClassInfo& GetClassInfo() const final {
        return *m_pDescriptor;
    }
};
using CRuntimeDefinedObject = CRuntimeDefined<CObject>;
namespace detail {
// The existing engine-neutral dispatch boundary supports copied value
// signatures, not references or noexcept/ref-qualified virtual methods.
template <class> struct CGeneratedSignature : std::false_type {};
template <class C, class R, class... A>
struct CGeneratedSignature<R (C::*)(A...)>
    : std::bool_constant<!std::is_reference_v<R> && (!std::is_reference_v<A> && ...)> {
    using Result = R;
};
template <class C, class R, class... A>
struct CGeneratedSignature<R (C::*)(A...) const> : CGeneratedSignature<R (C::*)(A...)> {};
// A generated virtual override carries the exact declaring member-pointer
// type. Names select the reflected method; identity independently verifies
// its ABI before any fallback decision, conversion or callback execution.
template <class MethodPointer>
void require_generated_signature(const CObject& object, std::string_view key) {
    static_assert(CGeneratedSignature<MethodPointer>::value);
    if (object.GetClassInfo().method(key).nativeMemberPointerType().id() !=
        ilcpl::type_id<MethodPointer>())
        throw std::invalid_argument("generated runtime method signature mismatch");
}
template <class MethodPointer>
bool has_generated_implementation(const CObject& object, std::string_view key) {
    require_generated_signature<MethodPointer>(object, key);
    return lo6rs::detail::require_object_cast<const CRuntimeDefinedClass>(object.GetClassInfo())
        .hasRuntimeImplementation(key);
}
template <class R, class MethodPointer>
R invoke_generated(CObjectView receiver, std::string_view key,
                   const std::vector<memory::any>& args) {
    static_assert(CGeneratedSignature<MethodPointer>::value,
                  "generated methods require non-noexcept const or nonconst value signatures");
    // Do not instantiate value dispatch for a rejected signature: a reference
    // result would otherwise attempt to return a reference into a temporary any.
    if constexpr (CGeneratedSignature<MethodPointer>::value) {
        static_assert(std::is_same_v<R, typename CGeneratedSignature<MethodPointer>::Result>);
        require_generated_signature<MethodPointer>(receiver.read(), key);
        if constexpr (std::is_void_v<R>)
            (void)dispatch_runtime_method(receiver, key, args);
        else
            return memory::any_cast<R>(dispatch_runtime_method(receiver, key, args));
    } else {
        throw std::logic_error("unsupported generated signature");
    }
}
// A header-visible method contract supplies actual named C++ overrides, not
// merely runtime descriptors. Unlisted classes contribute no template layer.
// The base chain composes each contract once, starting with the least-derived
// native type. All layers use the final native base for qualified fallback.
template <class Declaring> struct CGeneratedMethodContract {
    static constexpr bool PRESENT = false;
    static void registerMethods(CClassInfo*) {}
    static bool contains(std::string_view) {
        return false;
    }
    template <class Native, class Parent> using CUnknown = Parent;
    template <class Native, class Parent> using CRuntime = Parent;
};
template <class Native, class Current = Native> struct CGeneratedBridgeLayers {
    using Previous = CGeneratedBridgeLayers<Native, typename Current::Lo6rsParent>;
    using Contract = CGeneratedMethodContract<Current>;
    static constexpr bool PRESENT = Contract::PRESENT || Previous::PRESENT;
    using CUnknown = typename Contract::template CUnknown<Native, typename Previous::CUnknown>;
    using CRuntime = typename Contract::template CRuntime<Native, typename Previous::CRuntime>;
    static bool contains(std::string_view key) {
        return Contract::contains(key) || Previous::contains(key);
    }
};
template <class Native> struct CGeneratedBridgeLayers<Native, CObject> {
    static constexpr bool PRESENT = false;
    using CUnknown = Native;
    using CRuntime = CRuntimeDefined<Native>;
    static bool contains(std::string_view) {
        return false;
    }
};
template <class Unknown, class Runtime, class Native>
void install_method_bridges(CClassInfo& builder, std::initializer_list<std::string_view> keys) {
    static_assert(!std::is_abstract_v<Unknown> && !std::is_abstract_v<Runtime>,
                  "generated bridge missing a native abstract method");
    // Check the complete effective contract even if construction is unavailable.
    for (auto method_ptr : builder.methods()) {
        const auto& key = method_ptr->name().m_programmatic;
        const bool covered_bool = std::find(keys.begin(), keys.end(), key) != keys.end() ||
                                  CGeneratedBridgeLayers<Native>::contains(key);
        if (method_ptr->isRuntimeExtensible() && !covered_bool)
            throw std::invalid_argument("generated bridge missing inherited method: " +
                                        std::string(key));
        if (covered_bool && !method_ptr->isRuntimeExtensible())
            throw std::invalid_argument("native method shadows generated runtime override: " +
                                        std::string(key));
    }
    static_assert(
        std::default_initializable<Unknown>,
        "automatic native bridge requires a compatible unknown factory; declare custom bridges");
    static_assert(
        std::constructible_from<Runtime, const CClassInfo&>,
        "automatic native bridge requires a compatible runtime factory; declare custom bridges");
    builder.setGeneratedBridges(
        +[]() -> std::unique_ptr<CObject> { return std::make_unique<Unknown>(); },
        [](const CClassInfo& info) -> std::unique_ptr<CObject> {
            return std::make_unique<Runtime>(info);
        });
}
template <class Native> void install_default_bridges(CClassInfo& builder) {
    if constexpr (Native::LO6RS_BRIDGE_CONTRACT == NativeBridgeContract::CUSTOM) {
        static_assert(!std::is_final_v<Native>, "final class cannot supply derived native bridges");
        // Exceptional factories are registered independently. Strict consumers
        // need not link one; a typed permissive entry point checks its promise.
    } else if constexpr (Native::LO6RS_BRIDGE_CONTRACT == NativeBridgeContract::AUTOMATIC &&
                         !std::is_final_v<Native>) {
        using Layers = CGeneratedBridgeLayers<Native>;
        if constexpr (Layers::PRESENT) {
            // The completeness assertion in install_method_bridges owns
            // rejection of abstract generated classes, not a final-class warning.
            struct CUnknownInternal : Layers::CUnknown {
                CNativeClassId nativeExactClass() const noexcept override {
                    return native_class_id<CUnknownInternal>();
                }
            };
            using RuntimeParent = typename Layers::CRuntime;
            struct CRuntimeDefinedInternal : RuntimeParent {
                using RuntimeParent::RuntimeParent;
            };
            install_method_bridges<CUnknownInternal, CRuntimeDefinedInternal, Native>(builder, {});
        } else {
            static_assert(!std::is_abstract_v<Native> && std::default_initializable<Native>,
                          "automatic native bridge requires a compatible unknown factory; supply a "
                          "method list or declare custom bridges");
            if constexpr (!std::is_abstract_v<Native> && std::default_initializable<Native>) {
                struct CUnknownInternal final : Native {
                    CNativeClassId nativeExactClass() const noexcept override {
                        return native_class_id<CUnknownInternal>();
                    }
                };
                install_method_bridges<CUnknownInternal, CRuntimeDefined<Native>, Native>(builder,
                                                                                          {});
            }
        }
    }
}
inline const CClassInfo& native_runtime_base(const CClassInfo& cls) {
    auto* native_ptr = &cls;
    while (object_cast<const CRuntimeDefinedClass>(native_ptr)) {
        native_ptr = native_ptr->parent();
        if (!native_ptr)
            throw std::invalid_argument("runtime class requires a native base");
    }
    return *native_ptr;
}
} // namespace detail
// A generated native bridge is selected by the authoritative definition's
// native base. Publishing a definition is still an explicit host operation.
inline const CClassInfo& register_runtime_class(std::unique_ptr<CClassInfo> info_ptr) {
    if (!info_ptr || !info_ptr->parent())
        throw std::invalid_argument("runtime class requires a descriptor and parent");
    const auto& native = detail::native_runtime_base(*info_ptr->parent());
    auto factory = native.generatedRuntimeFactory();
    if (!factory && &native == &CObject::GetStaticClassInfo())
        factory = [](const CClassInfo& cls) {
            return std::make_unique<CRuntimeDefinedObject>(cls);
        };
    if (!factory)
        throw std::invalid_argument("native class has no generated runtime bridge");
    return register_runtime_class(std::move(info_ptr), std::move(factory));
}
} // namespace lo6rs
