/** @file
 * @brief Live, read-only reflection of LO6RS's authoritative descriptors.
 *
 * This header is opt-in: value-only programs need neither the registry nor an
 * application metadata provider. Including this implementation establishes the
 * standard metaclasses during startup.
 */
#pragma once
#include <lo6rs/reflection/registry.hpp>
#include <lo6rs/reflection/descriptor_cast.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/object_references.hpp>
#include <lo6rs/reflection/sequence.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/reflection/optional.hpp>

namespace lo6rs::detail {
struct CSelfReflectionBuilder {
    template <class T> static std::unique_ptr<CNormalClassInfo> begin(CNormalClassInfo** self_ptr, CName name) {
        auto info_ptr = std::make_unique<CNormalClassInfo>(self_ptr, std::move(name), &CObject::GetStaticClassInfo, &T::GetStaticClassInfo);
        info_ptr->markInspectionOnly();
        info_ptr->template setNativeObjectType<T>();
        // This describes the definition object, not the mutability of an
        // instance field represented by a CProperty.
        info_ptr->addMethod({"definitionReadOnly", "Definition Read-only"},
                            &CObject::definitionObject, boolean_type());
        return info_ptr;
    }
    template <class T> static void names(CClassInfo& info) {
        info.addReadOnlyProperty<T>(CName{"programmatic", "Programmatic Name"},
                                    value_type<memory::String>(),
                                    [](const T& descriptor) -> const memory::String& {
                                        return descriptor.m_name.m_programmatic;
                                    });
        info.addReadOnlyProperty<T>(
            CName{"human", "Human-readable Name"}, value_type<memory::String>(),
            [](const T& descriptor) -> const memory::String& { return descriptor.m_name.m_human; });
    }
    static const CClassInfo& GetClassInfo() {
        std::lock_guard lock(native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CNativeClassBuildGuard guard{info_ptr};
        auto result_ptr = begin<CClassInfo>(&info_ptr, {"lo6rs::CClassInfo", "Class Definition"});
        names<CClassInfo>(*result_ptr);
        result_ptr->addReadOnlyProperty<CClassInfo>(
            CName{"parent", "Parent"}, object_pointer_type<const CClassInfo>(),
            [](const CClassInfo& cls) -> const CClassInfo* const& { return cls.m_pParent; });
        result_ptr->addReadOnlyProperty<CClassInfo>(
            CName{"published", "Published"}, boolean_type(),
            [](const CClassInfo& cls) -> const bool& { return cls.m_bPublished; });
        result_ptr->addMethod({"properties", "Properties"}, &CClassInfo::properties,
                              sequence_type(object_pointer_type<const CProperty>(false)));
        result_ptr->addMethod({"methods", "Methods"}, &CClassInfo::methods,
                              sequence_type(object_pointer_type<const CMethod>(false)));
        result_ptr->addMethod({"constructible", "Constructible"}, &CClassInfo::constructible,
                              boolean_type());
        result_ptr->addMethod({"nativeDefinition", "Native Definition"},
                              &CClassInfo::nativeDefinition, boolean_type());
        register_builtin_class(*result_ptr);
        owner_ptr = std::move(result_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
    static const CClassInfo& propertyInfo() {
        std::lock_guard lock(native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CNativeClassBuildGuard guard{info_ptr};
        auto result_ptr = begin<CProperty>(&info_ptr, {"lo6rs::CProperty", "Property Definition"});
        names<CProperty>(*result_ptr);
        result_ptr->addReadOnlyProperty<CProperty>(
            CName{"type", "Type"}, shared_object_type<const CType>(false),
            [](const CProperty& property) -> const TypePtr& { return property.m_pType; });
        result_ptr->addReadOnlyProperty<CProperty>(
            CName{"runtime", "Runtime"}, boolean_type(),
            [](const CProperty& property) -> const bool& { return property.m_bRuntime; });
        result_ptr->addReadOnlyProperty<CProperty>(
            CName{"presentation", "Presentation"},
            enum_type<PropertyPresentation>(
                {{PropertyPresentation::NORMAL, {"NORMAL", "Normal"}},
                 {PropertyPresentation::NON_EDITABLE, {"NON_EDITABLE", "Non-editable"}},
                 {PropertyPresentation::HIDDEN, {"HIDDEN", "Hidden"}}}),
            [](const CProperty& property) -> const PropertyPresentation& {
                return property.m_presentation;
            });
        register_builtin_class(*result_ptr);
        owner_ptr = std::move(result_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
    static TypedType<Passing> passingType() {
        return enum_type<Passing>(
            {{Passing::VALUE, {"VALUE", "Value"}},
             {Passing::MUTABLE_REFERENCE, {"MUTABLE_REFERENCE", "Mutable Reference"}},
             {Passing::CONST_REFERENCE, {"CONST_REFERENCE", "Const Reference"}}});
    }
    static const CClassInfo& methodInfo() {
        std::lock_guard lock(native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CNativeClassBuildGuard guard{info_ptr};
        auto result_ptr = begin<CMethod>(&info_ptr, {"lo6rs::CMethod", "Method Definition"});
        names<CMethod>(*result_ptr);
        result_ptr->addReadOnlyProperty<CMethod>(
            {"returnType", "Return Type"}, shared_object_type<const CType>(),
            [](const CMethod& method) -> const TypePtr& { return method.m_pResult; });
        result_ptr->addReadOnlyProperty<CMethod>(
            {"returnPassing", "Return Passing"}, passingType(),
            [](const CMethod& method) -> const Passing& { return method.m_resultPassing; });
        result_ptr->addMethod({"parameters", "Parameters"}, &CMethod::parameterDefinitions,
                              sequence_type(object_pointer_type<const CParameter>(false)));
        result_ptr->addMethod({"isConst", "Const Receiver"}, &CMethod::isConst, boolean_type());
        result_ptr->addMethod({"runtimeExtensible", "Runtime Extensible"},
                              &CMethod::isRuntimeExtensible, boolean_type());
        result_ptr->addMethod(
            {"requiresRuntimeImplementation", "Requires Runtime Implementation"},
            &CMethod::requiresRuntimeImplementation, boolean_type());
        result_ptr->addMethod({"requiredParameters", "Required Parameters"},
                              &CMethod::requiredParameters, integer_type<std::size_t>());
        register_builtin_class(*result_ptr);
        owner_ptr = std::move(result_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
    static const CClassInfo& parameterInfo() {
        std::lock_guard lock(native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CNativeClassBuildGuard guard{info_ptr};
        auto result_ptr = begin<CParameter>(&info_ptr, {"lo6rs::CParameter", "Parameter Definition"});
        result_ptr->addReadOnlyProperty<CParameter>(
            {"name", "Name"}, value_type<memory::String>(),
            [](const CParameter& parameter) -> const memory::String& {
                return parameter.m_internalName;
            });
        result_ptr->addReadOnlyProperty<CParameter>(
            {"type", "Type"}, shared_object_type<const CType>(),
            [](const CParameter& parameter) -> const TypePtr& { return parameter.m_pType; });
        result_ptr->addReadOnlyProperty<CParameter>(
            {"passing", "Passing"}, passingType(),
            [](const CParameter& parameter) -> const Passing& { return parameter.m_passing; });
        result_ptr->addMethod({"hasDefault", "Has Default"}, &CParameter::hasDefault,
                              boolean_type());
        result_ptr->addNativeMethod({"defaultArgument", "Default Argument"},
                                    &CParameter::defaultArgument);
        register_builtin_class(*result_ptr);
        owner_ptr = std::move(result_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
    static const CClassInfo& typeInfo() {
        std::lock_guard lock(native_class_build_mutex());
        static std::unique_ptr<CNormalClassInfo> owner_ptr;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CNativeClassBuildGuard guard{info_ptr};
        auto result_ptr = begin<CType>(&info_ptr, {"lo6rs::CType", "Semantic Type"});
        auto kinds_ptr =
            enum_type<TypeKind>({{TypeKind::VALUE, {"VALUE", "Value"}},
                                 {TypeKind::INTEGER, {"INTEGER", "Integer"}},
                                 {TypeKind::FLOATING, {"FLOATING", "Floating"}},
                                 {TypeKind::POINTER, {"POINTER", "Pointer"}},
                                 {TypeKind::REFERENCE, {"REFERENCE", "Reference"}},
                                 {TypeKind::ARRAY, {"ARRAY", "Array"}},
                                 {TypeKind::SEQUENCE, {"SEQUENCE", "Sequence"}},
                                 {TypeKind::LIST_ITEM, {"LIST_ITEM", "List Item"}},
                                 {TypeKind::OBJECT, {"OBJECT", "Object"}},
                                 {TypeKind::OPTIONAL, {"OPTIONAL", "Optional"}},
                                 {TypeKind::ENUMERATION, {"ENUMERATION", "Enumeration"}},
                                 {TypeKind::VOID_TYPE, {"VOID_TYPE", "Void"}},
                                 {TypeKind::BITFIELD, {"BITFIELD", "Bitfield"}},
                                 {TypeKind::ASSOCIATIVE, {"ASSOCIATIVE", "Associative"}},
                                 {TypeKind::BLOB, {"BLOB", "Blob"}},
                                 {TypeKind::IMAGE, {"IMAGE", "Image"}},
                                 {TypeKind::VARIANT, {"VARIANT", "Variant"}}});
        auto semantics_ptr = enum_type<SemanticKind>(
            {{SemanticKind::NONE, {"NONE", "None"}},
             {SemanticKind::POINT, {"POINT", "Point"}},
             {SemanticKind::LINE, {"LINE", "Line"}},
             {SemanticKind::RECTANGLE, {"RECTANGLE", "Rectangle"}},
             {SemanticKind::POLYGON, {"POLYGON", "Polygon"}},
             {SemanticKind::COLOR, {"COLOR", "Color"}},
             {SemanticKind::LOCALIZED_STRING, {"LOCALIZED_STRING", "Localized String"}}});
        auto size_ptr = integer_type<std::size_t>();
        auto child_ptr = object_pointer_type<const CType>();
        result_ptr->addMethod({"kind", "Kind"}, &CType::kind, kinds_ptr);
        result_ptr->addMethod({"semanticKind", "Semantic Kind"}, &CType::semanticKind,
                              semantics_ptr);
        result_ptr->addMethod({"size", "Native Size"}, &CType::size, size_ptr);
        result_ptr->addMethod({"alignment", "Native Alignment"}, &CType::alignment, size_ptr);
        result_ptr->addMethod({"nullable", "Nullable"}, &CType::nullable, boolean_type());
        result_ptr->addMethod({"fixedExtent", "Fixed Extent"}, &CType::fixedExtent,
                              optional_type(size_ptr));
        result_ptr->addMethod({"referencedClass", "Referenced Class"}, &CType::referencedClass,
                              object_pointer_type<const CClassInfo>());
        result_ptr->addMethod({"pointeeConst", "Const Pointee"}, &CType::pointeeConst,
                              boolean_type());
        result_ptr->addMethod({"orderedKeys", "Ordered Keys"}, &CType::orderedKeys,
                              boolean_type());
        result_ptr->addMethod({"objectReferenceKind", "Object Reference Kind"},
                              &CType::objectReferenceKind,
                              enum_type<ObjectReferenceKind>(
                                  {{ObjectReferenceKind::NONE, {"NONE", "None"}},
                                   {ObjectReferenceKind::BORROWED, {"BORROWED", "Borrowed"}},
                                   {ObjectReferenceKind::SHARED, {"SHARED", "Shared"}},
                                   {ObjectReferenceKind::WEAK, {"WEAK", "Weak"}}}));
        result_ptr->addNativeMethod({"choices", "Enumeration Choices"}, &CType::choices);
        result_ptr->addNativeMethod({"bitfieldMembers", "Bitfield Members"},
                                    &CType::bitfieldMembers);
        result_ptr->addMethod({"elementType", "Element Type"}, &CType::elementType, child_ptr);
        result_ptr->addMethod({"keyType", "Key Type"}, &CType::keyType, child_ptr);
        result_ptr->addMethod({"mappedType", "Mapped Type"}, &CType::mappedType, child_ptr);
        result_ptr->addMethod({"alternativeCount", "Alternative Count"},
                              &CType::alternativeCount, size_ptr);
        result_ptr->addMethod({"alternativeType", "Alternative Type"}, &CType::alternativeType,
                              child_ptr, size_ptr);
        result_ptr->addMethod({"supportsOwnedValue", "Supports Owned Value"},
                              &CType::supportsOwnedValue, boolean_type());
        // Preserve the existing native long-double bounds view. Concrete
        // numeric metaclasses below expose exact native limits as well.
        result_ptr->addNativeMethod({"numericBounds", "Numeric Bounds"}, &CType::numericBounds);
        register_builtin_class(*result_ptr);
        owner_ptr = std::move(result_ptr);
        guard.m_bComplete = true;
        return *info_ptr;
    }
};
// The owner and accessor are keyed only by the actual native descriptor
// class, not by a configuration callback or a compiler-dependent type name.
template <class D> std::unique_ptr<CNormalClassInfo>& concrete_descriptor_owner() {
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    return owner_ptr;
}
template <class D> CNormalClassInfo*& concrete_descriptor_slot() {
    static CNormalClassInfo* info_ptr = nullptr;
    return info_ptr;
}
template <class D> const CClassInfo& concrete_descriptor_class() {
    return *concrete_descriptor_slot<D>();
}
} // namespace lo6rs::detail

namespace lo6rs {
/// Publish one explicitly named, read-only concrete metaclass. A repeat with
/// the same name returns the published class without reconfiguring it.
/// Names are chosen by the application, not derived from RTTI or ABI names.
namespace detail {
template <bool Builtin, SelfReflectableDescriptor D, class Configure>
const CClassInfo& register_type_descriptor_class_impl(CName name, Configure configure) {
    std::lock_guard lock(detail::native_class_build_mutex());
    auto& owner_ptr = detail::concrete_descriptor_owner<D>();
    auto& info_ptr = detail::concrete_descriptor_slot<D>();
    if (info_ptr) {
        if (info_ptr->name() != name)
            throw std::invalid_argument("descriptor class already has a different name");
        return *info_ptr;
    }
    // Install the temporary legacy hook before resolving any metadata dependency.
    // Configuration can inspect its own provisional class identity. A failed
    // build must restore both the slot and hook, not publish a dangling identity.
    detail::CNativeClassBuildGuard guard{info_ptr};
    struct CHookRollback {
        ClassAccessor m_previous;
        bool m_bComplete = false;
        ~CHookRollback() {
            if (!m_bComplete)
                detail::g_pDescriptorClass<D> = m_previous;
        }
    } hook_guard{detail::g_pDescriptorClass<D>};
    detail::g_pDescriptorClass<D> = &detail::concrete_descriptor_class<D>;
    auto builder_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, std::move(name), &CType::GetStaticClassInfo, &D::GetStaticClassInfo);
    info_ptr->markInspectionOnly();
    info_ptr->template setNativeObjectType<D>();
    std::invoke(configure, *info_ptr);
    if constexpr (Builtin)
        detail::register_builtin_class(*info_ptr);
    else
        detail::register_native_class(*info_ptr, true);
    owner_ptr = std::move(builder_ptr);
    guard.m_bComplete = true;
    hook_guard.m_bComplete = true;
    return *info_ptr;
}

} // namespace detail

template <SelfReflectableDescriptor D, class Configure>
const CClassInfo& register_type_descriptor_class(CName name, Configure configure) {
    return detail::register_type_descriptor_class_impl<false, D>(std::move(name), std::move(configure));
}

namespace detail {
template <class D, class T> void register_numeric_descriptor(CName name, TypedType<T> type_ptr) {
    (void)register_type_descriptor_class_impl<true, D>(std::move(name), [&](CClassInfo& info) {
        info.addMethod({"minimum", "Minimum"}, &D::minimum, type_ptr);
        info.addMethod({"maximum", "Maximum"}, &D::maximum, type_ptr);
        info.addMethod({"initialValue", "Initial Value"}, &D::initialValue, type_ptr);
    });
}
template <std::integral T>
void register_integer_descriptor(std::string_view programmatic, std::string_view human) {
    register_numeric_descriptor<CIntegerType<T>>(CName{programmatic, human}, integer_type<T>());
}
} // namespace detail

/// Publish the five base metaclasses and the standard fixed-width numeric
/// metaclasses. The startup registrar calls this automatically; repeated
/// calls are retained for migration compatibility.
inline void initialize_self_reflection() {
    detail::g_pDescriptorClass<CClassInfo> = &detail::CSelfReflectionBuilder::GetClassInfo;
    detail::g_pDescriptorClass<CProperty> = &detail::CSelfReflectionBuilder::propertyInfo;
    detail::g_pDescriptorClass<CType> = &detail::CSelfReflectionBuilder::typeInfo;
    detail::g_pDescriptorClass<CMethod> = &detail::CSelfReflectionBuilder::methodInfo;
    detail::g_pDescriptorClass<CParameter> = &detail::CSelfReflectionBuilder::parameterInfo;
    (void)CClassInfo::GetStaticClassInfo();
    (void)CProperty::GetStaticClassInfo();
    (void)CType::GetStaticClassInfo();
    (void)CMethod::GetStaticClassInfo();
    (void)CParameter::GetStaticClassInfo();
    detail::register_integer_descriptor<std::int8_t>("lo6rs::CInt8Type",
                                                     "Signed 8-bit Integer Type");
    detail::register_integer_descriptor<std::uint8_t>("lo6rs::CUInt8Type",
                                                      "Unsigned 8-bit Integer Type");
    detail::register_integer_descriptor<std::int16_t>("lo6rs::CInt16Type",
                                                      "Signed 16-bit Integer Type");
    detail::register_integer_descriptor<std::uint16_t>("lo6rs::CUInt16Type",
                                                       "Unsigned 16-bit Integer Type");
    detail::register_integer_descriptor<std::int32_t>("lo6rs::CInt32Type",
                                                      "Signed 32-bit Integer Type");
    detail::register_integer_descriptor<std::uint32_t>("lo6rs::CUInt32Type",
                                                       "Unsigned 32-bit Integer Type");
    detail::register_integer_descriptor<std::int64_t>("lo6rs::CInt64Type",
                                                      "Signed 64-bit Integer Type");
    detail::register_integer_descriptor<std::uint64_t>("lo6rs::CUInt64Type",
                                                       "Unsigned 64-bit Integer Type");
    detail::register_numeric_descriptor<CFloatType<float>>(
        {"lo6rs::CFloat32Type", "32-bit Floating Type"}, float_type<float>());
    detail::register_numeric_descriptor<CFloatType<double>>(
        {"lo6rs::CFloat64Type", "64-bit Floating Type"}, float_type<double>());
}
namespace detail {
[[maybe_unused]] inline const bool DESCRIPTOR_CLASS_REGISTRATION =
    ((void)initialize_self_reflection(), true);
}
} // namespace lo6rs
