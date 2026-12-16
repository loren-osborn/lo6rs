/** @file
 * @brief Portable reflected runtime-class declarations and trusted reconstruction.
 */
#pragma once
#include <lo6rs/serialization.hpp>
#include <lo6rs/reflection/descriptor_cast.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/reflection/variant.hpp>
#include <lo6rs/localization.hpp>

namespace lo6rs::schema {
// This is a transport vocabulary, not a replacement for authoritative CType
// objects. Numbers stay exact; strings are never localized identifiers.
using SchemaArgument = std::variant<std::uint64_t, double, std::string>;
using SchemaArguments = std::vector<SchemaArgument>;
struct CSchemaType final : CObject {
    std::string m_kind;
    SchemaArguments m_arguments;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CSchemaType, CObject);
};
struct CSchemaProperty final : CObject {
    std::string m_programmatic, m_human;
    PropertyPresentation m_presentation = PropertyPresentation::NORMAL;
    CSchemaType m_type;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CSchemaProperty, CObject);
};
struct CSchemaClass final : CObject {
    std::string m_programmatic, m_human, m_parent;
    bool m_bParentLocal = false;
    std::vector<CSchemaProperty> m_properties;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CSchemaClass, CObject);
};
struct CSchemaDocument final : CObject {
    std::uint32_t m_version = 1;
    std::vector<CSchemaClass> m_classes;
    LO6RS_DECLARE_CLASS_NO_BRIDGES(CSchemaDocument, CObject);
};
/// Validate aggregate budgets before constructing any runtime classes or invoking codecs.
[[nodiscard]] inline CResult<std::monostate>
tryValidateSchemaLimits(const CSchemaDocument& document, const serialization::CContext& options) {
    CCallStackDebugContext ctx;
    const auto& limits = options.limits();
    if (document.m_classes.size() > limits.m_maxCollection)
        LO6RS_FAIL(ctx, CError("schema class limit exceeded"));
    auto properties = limits.m_maxCollection;
    auto arguments = limits.m_maxCollection;
    auto bytes = limits.m_maxGraphBytes;
    auto consume = [&](std::string_view value) {
        if (value.size() > limits.m_maxString || value.size() > bytes)
            return false;
        bytes -= value.size();
        return true;
    };
    for (const auto& declaration : document.m_classes) {
        if (!consume(declaration.m_programmatic) || !consume(declaration.m_human) ||
            !consume(declaration.m_parent))
            LO6RS_FAIL(ctx, CError("schema string limit exceeded"));
        if (declaration.m_properties.size() > properties)
            LO6RS_FAIL(ctx, CError("schema property limit exceeded"));
        properties -= declaration.m_properties.size();
        for (const auto& property : declaration.m_properties) {
            if (!consume(property.m_programmatic) || !consume(property.m_human) ||
                !consume(property.m_type.m_kind))
                LO6RS_FAIL(ctx, CError("schema string limit exceeded"));
            if (property.m_type.m_arguments.size() > arguments)
                LO6RS_FAIL(ctx, CError("schema argument limit exceeded"));
            arguments -= property.m_type.m_arguments.size();
            for (const auto& arg : property.m_type.m_arguments)
                if (auto text_ptr = std::get_if<std::string>(&arg); text_ptr && !consume(*text_ptr))
                    LO6RS_FAIL(ctx, CError("schema string limit exceeded"));
        }
    }
    return std::monostate{};
}

namespace detail {
template <class T, class Configure>
const CClassInfo& record_class(CNormalClassInfo*& info_ptr,
                               std::unique_ptr<CNormalClassInfo>& owner_ptr, CName name,
                               Configure configure) {
    lo6rs::detail::CNativeClassBuildGuard guard{info_ptr};
    auto builder_ptr = std::make_unique<CNormalClassInfo>(
        &info_ptr, std::move(name), &CObject::GetStaticClassInfo, &T::GetStaticClassInfo);
    builder_ptr->template setFactory<T>();
    configure(*builder_ptr);
    lo6rs::detail::register_native_class(*builder_ptr, true);
    owner_ptr = std::move(builder_ptr);
    guard.m_bComplete = true;
    return *info_ptr;
}
inline auto presentation_type() {
    return enum_type<PropertyPresentation>(
        {{PropertyPresentation::NORMAL, {"NORMAL", "Normal"}},
         {PropertyPresentation::NON_EDITABLE, {"NON_EDITABLE", "Non-editable"}},
         {PropertyPresentation::HIDDEN, {"HIDDEN", "Hidden"}}});
}
} // namespace detail
inline const CClassInfo& CSchemaType::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    return detail::record_class<CSchemaType>(
        info_ptr, owner_ptr, {"lo6rs::schema::CSchemaType", "Schema Type"}, [](CClassInfo& cls) {
            cls.addProperty({"kind", "Kind"}, &CSchemaType::m_kind, string_type());
            cls.addProperty({"arguments", "Arguments"}, &CSchemaType::m_arguments,
                            sequence_type(variant_type(integer_type<std::uint64_t>(),
                                                       float_type<double>(), string_type())));
        });
}
inline const CClassInfo& CSchemaProperty::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    (void)CSchemaType::GetStaticClassInfo();
    return detail::record_class<CSchemaProperty>(
        info_ptr, owner_ptr, {"lo6rs::schema::CSchemaProperty", "Schema Property"},
        [](CClassInfo& cls) {
            cls.addProperty({"programmatic", "Programmatic"}, &CSchemaProperty::m_programmatic,
                            string_type());
            cls.addProperty({"human", "Human"}, &CSchemaProperty::m_human, string_type());
            cls.addProperty({"presentation", "Presentation"}, &CSchemaProperty::m_presentation,
                            detail::presentation_type());
            cls.addProperty({"type", "Type"}, &CSchemaProperty::m_type, object_type<CSchemaType>());
        });
}
inline const CClassInfo& CSchemaClass::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    (void)CSchemaProperty::GetStaticClassInfo();
    return detail::record_class<CSchemaClass>(
        info_ptr, owner_ptr, {"lo6rs::schema::CSchemaClass", "Schema Class"}, [](CClassInfo& cls) {
            cls.addProperty({"programmatic", "Programmatic"}, &CSchemaClass::m_programmatic,
                            string_type());
            cls.addProperty({"human", "Human"}, &CSchemaClass::m_human, string_type());
            cls.addProperty({"parent", "Parent"}, &CSchemaClass::m_parent, string_type());
            cls.addProperty({"parentLocal", "Parent Local"}, &CSchemaClass::m_bParentLocal,
                            boolean_type());
            cls.addProperty({"properties", "Properties"}, &CSchemaClass::m_properties,
                            sequence_type(object_type<CSchemaProperty>()));
        });
}
inline const CClassInfo& CSchemaDocument::GetStaticClassInfo() {
    std::lock_guard lock(lo6rs::detail::native_class_build_mutex());
    static std::unique_ptr<CNormalClassInfo> owner_ptr;
    static CNormalClassInfo* info_ptr = nullptr;
    if (info_ptr)
        return *info_ptr;
    (void)CSchemaClass::GetStaticClassInfo();
    return detail::record_class<CSchemaDocument>(
        info_ptr, owner_ptr, {"lo6rs::schema::CSchemaDocument", "Schema Document"},
        [](CClassInfo& cls) {
            cls.addProperty({"version", "Version"}, &CSchemaDocument::m_version,
                            integer_type<std::uint32_t>());
            cls.addProperty({"classes", "Classes"}, &CSchemaDocument::m_classes,
                            sequence_type(object_type<CSchemaClass>()));
        });
}

/// Require the canonical tagged representation and an exact round trip.
template <class T>
    requires std::is_arithmetic_v<T>
[[nodiscard]] CResult<T> tryNumericArgument(const SchemaArgument& arg) {
    CCallStackDebugContext ctx;
    if constexpr (std::integral<T>) {
        const auto* bits_ptr = std::get_if<std::uint64_t>(&arg);
        if (!bits_ptr)
            LO6RS_FAIL(ctx, CError("schema integer requires a word argument"));
        const auto bits = *bits_ptr;
        const auto result = static_cast<T>(bits);
        if (static_cast<std::uint64_t>(result) != bits)
            LO6RS_FAIL(ctx, CError("noncanonical schema integer"));
        return result;
    } else {
        const auto* number_ptr = std::get_if<double>(&arg);
        if (!number_ptr)
            LO6RS_FAIL(ctx, CError("schema floating value requires a double argument"));
        const auto number = *number_ptr;
        if (!std::isfinite(number) ||
            number < static_cast<double>(std::numeric_limits<T>::lowest()) ||
            number > static_cast<double>(std::numeric_limits<T>::max()))
            LO6RS_FAIL(ctx, CError("invalid schema floating value"));
        const auto result = static_cast<T>(number);
        if (static_cast<double>(result) != number)
            LO6RS_FAIL(ctx, CError("inexact schema floating value"));
        return result;
    }
}

namespace detail {
using serialization::CError;
inline CResult<std::monostate> argument_count_impl(const SchemaArguments& args, std::size_t count,
                                                   CCallStackDebugContext& ctx) {
    if (args.size() != count)
        LO6RS_FAIL(ctx, CError("wrong schema argument count"));
    return std::monostate{};
}
template <class T> SchemaArgument number(T value) {
    if constexpr (std::integral<T>)
        return static_cast<std::uint64_t>(value);
    else
        return static_cast<double>(value);
}
inline CResult<std::monostate> check_class_name_impl(const CName& name,
                                                     CCallStackDebugContext& ctx) {
    auto valid = name.validateImpl(ctx);
    if (valid.encounteredError())
        return valid;
    if (std::string_view(name.m_programmatic).starts_with("lo6rs::"))
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                               "schema cannot define a reserved library class"));
    for (const auto* cls_ptr : class_registry())
        if (cls_ptr->name().m_programmatic == name.m_programmatic ||
            cls_ptr->name().m_human == name.m_human)
            LO6RS_FAIL(ctx, CError(ErrorCode::DUPLICATE_CLASS_NAME,
                                   "schema cannot shadow a globally published class"));
    return std::monostate{};
}
inline void check_class_name(const CName& name) {
    CCallStackDebugContext ctx;
    (void)serialization::detail::legacy_result_value(check_class_name_impl(name, ctx));
}
inline CResult<std::monostate> check_clean_impl(const CObject& object,
                                                CCallStackDebugContext& ctx) {
    if (object.genericData() || !object.dynamicProperties().empty())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                               "schema records cannot contain supplemental fields"));
    return std::monostate{};
}
inline void check_clean(const CObject& object) {
    CCallStackDebugContext ctx;
    (void)serialization::detail::legacy_result_value(check_clean_impl(object, ctx));
}
} // namespace detail

/// Allowlisted descriptor factories. A schema may select only a registered
/// codec key. Native callbacks never form part of the persisted document.
class CSchemaRegistry {
    using Status = CResult<std::monostate>;
    struct CCodecEntry {
        std::string m_kind;
        std::function<std::optional<SchemaArguments>(const CType&)> m_capture;
        std::function<CResult<TypePtr>(const SchemaArguments&, CCallStackDebugContext&, bool)>
            m_rebuild;
        std::function<Status(CRuntimeDefinedClass&, CName, const SchemaArguments&,
                             PropertyPresentation, CCallStackDebugContext&, bool)>
            m_add;
    };
    std::vector<CCodecEntry> m_codecs;
    CResult<const CCodecEntry*> findImpl(std::string_view key, CCallStackDebugContext& ctx) const {
        for (const auto& codec : m_codecs)
            if (codec.m_kind == key)
                return &codec;
        LO6RS_FAIL(ctx, CError("unregistered schema type: " + std::string(key)));
    }
    template <class T, class Descriptor, class Factory>
    void addNumeric(std::string key, Factory factory) {
        registerBuiltin<T>(
            std::move(key),
            [](const CType& type) -> std::optional<SchemaArguments> {
                auto* descriptor_ptr = descriptor_cast<Descriptor>(&type);
                if (!descriptor_ptr)
                    return std::nullopt;
                return SchemaArguments{detail::number(descriptor_ptr->minimum()),
                                       detail::number(descriptor_ptr->maximum()),
                                       detail::number(descriptor_ptr->initialValue())};
            },
            [factory](const SchemaArguments& args,
                      CCallStackDebugContext& ctx) -> CResult<TypedType<T>> {
                using Result = CResult<TypedType<T>>;
                auto count = detail::argument_count_impl(args, 3, ctx);
                if (count.encounteredError())
                    return Result::propagateFailure(count);
                auto min = tryNumericArgument<T>(args[0]);
                if (min.encounteredError())
                    return Result::propagateFailure(min);
                auto max = tryNumericArgument<T>(args[1]);
                if (max.encounteredError())
                    return Result::propagateFailure(max);
                auto initial = tryNumericArgument<T>(args[2]);
                if (initial.encounteredError())
                    return Result::propagateFailure(initial);
                return factory(min.value(), max.value(), initial.value());
            });
    }
    template <std::integral T> void addInteger(std::string key) {
        addNumeric<T, CIntegerType<T>>(std::move(key), [](T minimum, T maximum, T initial) {
            return tryIntegerType<T>(minimum, maximum, initial);
        });
    }
    template <std::floating_point T> void addFloat(std::string key) {
        addNumeric<T, CFloatType<T>>(std::move(key), [](T minimum, T maximum, T initial) {
            return tryFloatType<T>(minimum, maximum, initial);
        });
    }

public:
    /// Include lo6rs/self_reflection.hpp and call initialize_self_reflection()
    /// in the application bootstrap before constructing the registry.
    CSchemaRegistry() {
        (void)CType::GetStaticClassInfo();
        addInteger<std::int8_t>("i8");
        addInteger<std::uint8_t>("u8");
        addInteger<std::int16_t>("i16");
        addInteger<std::uint16_t>("u16");
        addInteger<std::int32_t>("i32");
        addInteger<std::uint32_t>("u32");
        addInteger<std::int64_t>("i64");
        addInteger<std::uint64_t>("u64");
        addFloat<float>("f32");
        addFloat<double>("f64");
        registerBuiltin<bool>(
            "bool",
            [](const CType& type) -> std::optional<SchemaArguments> {
                if (type.equals(*boolean_type()))
                    return SchemaArguments{std::uint64_t{0}};
                if (type.equals(*boolean_type(true)))
                    return SchemaArguments{std::uint64_t{1}};
                return std::nullopt;
            },
            [](const SchemaArguments& args,
               CCallStackDebugContext& ctx) -> CResult<TypedType<bool>> {
                auto count = detail::argument_count_impl(args, 1, ctx);
                if (count.encounteredError())
                    return CResult<TypedType<bool>>::propagateFailure(count);
                auto value = tryNumericArgument<bool>(args[0]);
                if (value.encounteredError())
                    return CResult<TypedType<bool>>::propagateFailure(value);
                return boolean_type(value.value());
            });
        registerBuiltin<std::string>(
            "string",
            [](const CType& type) -> std::optional<SchemaArguments> {
                if (type.equals(*string_type()))
                    return SchemaArguments{};
                if (auto* descriptor = object_cast<const CDefaultValueType<std::string>>(&type))
                    return SchemaArguments{descriptor->initialValue()};
                return std::nullopt;
            },
            [](const SchemaArguments& args,
               CCallStackDebugContext& ctx) -> CResult<TypedType<std::string>> {
                if (args.empty())
                    return string_type();
                auto count = detail::argument_count_impl(args, 1, ctx);
                if (count.encounteredError())
                    return CResult<TypedType<std::string>>::propagateFailure(count);
                const auto* text_ptr = std::get_if<std::string>(&args[0]);
                if (!text_ptr)
                    LO6RS_FAIL(ctx, CError("schema string default requires a string argument"));
                return value_type(*text_ptr);
            });
        registerBuiltin<localization::CLocalizedString>(
            "localized-string",
            [](const CType& type) -> std::optional<SchemaArguments> {
                if (type.equals(*localization::localized_string_type()))
                    return SchemaArguments{};
                return std::nullopt;
            },
            [](const SchemaArguments& args,
               CCallStackDebugContext& ctx) -> CResult<TypedType<localization::CLocalizedString>> {
                auto count = detail::argument_count_impl(args, 0, ctx);
                if (count.encounteredError())
                    return CResult<TypedType<localization::CLocalizedString>>::propagateFailure(
                        count);
                return localization::localized_string_type();
            });
    }

private:
    template <class T, class Capture, class Rebuild>
    Status registerCodec(std::string key, Capture capture, Rebuild rebuild, bool legacy) {
        CCallStackDebugContext ctx;
        if (key.empty() || hasCodec(key))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                   "empty or duplicate schema codec key"));
        auto checked = [rebuild = std::move(rebuild),
                        legacy](const SchemaArguments& args, CCallStackDebugContext& context,
                                bool allow_legacy) -> CResult<TypedType<T>> {
            if (legacy && !allow_legacy)
                LO6RS_FAIL(context, CError(ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
                                           "legacy schema codec requires compatibility mode"));
            auto result = std::invoke(rebuild, args, context);
            if (result.encounteredError())
                return result;
            const auto& type_ptr = result.value();
            if (!lo6rs::detail::valid_owned_value_layout(type_ptr) ||
                type_ptr->nativeType() != ilcpl::type_id<std::remove_cvref_t<T>>())
                LO6RS_FAIL(context, CError("invalid reconstructed schema type"));
#if LO6RS_HAS_EXCEPTIONS
            if (allow_legacy && !type_ptr->supportsResultValueOperations()) {
                CRuntimeValue initial(type_ptr);
                type_ptr->validate(initial.address());
            } else
#endif
            {
                auto initial = CRuntimeValue::createDefaultImpl(type_ptr, context);
                if (initial.encounteredError())
                    return CResult<TypedType<T>>::propagateFailure(initial);
                auto valid = type_ptr->validateImpl(initial.value().address(), context);
                if (valid.encounteredError())
                    return CResult<TypedType<T>>::propagateFailure(valid);
            }
            return type_ptr;
        };
        m_codecs.push_back(
            {std::move(key), std::move(capture),
             [checked](const SchemaArguments& args, CCallStackDebugContext& context,
                       bool allow_legacy) -> CResult<TypePtr> {
                 auto result = checked(args, context, allow_legacy);
                 if (result.encounteredError())
                     return CResult<TypePtr>::propagateFailure(result);
                 return TypePtr(result.value());
             },
             [checked](CRuntimeDefinedClass& cls, CName name, const SchemaArguments& args,
                       PropertyPresentation presentation, CCallStackDebugContext& context,
                       bool allow_legacy) -> Status {
                 auto result = checked(args, context, allow_legacy);
                 if (result.encounteredError())
                     return Status::propagateFailure(result);
                 return cls.addRuntimePropertyImpl(std::move(name), result.value(), presentation,
                                                   context, allow_legacy);
             }});
        return std::monostate{};
    }
    template <class T, class Capture, class Rebuild>
    void registerBuiltin(std::string key, Capture capture, Rebuild rebuild) {
        auto result =
            registerCodec<T>(std::move(key), std::move(capture), std::move(rebuild), false);
        (void)serialization::detail::legacy_result_value(std::move(result));
    }

public:
    /// A checked reconstruction callback returns a typed descriptor result.
    template <class T, class Capture, class Rebuild>
    [[nodiscard]] Status tryAddType(std::string key, Capture capture, Rebuild rebuild) {
        return registerCodec<T>(std::move(key), std::move(capture), std::move(rebuild), false);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    template <class T, class Capture, class Rebuild>
    void addType(std::string key, Capture capture, Rebuild rebuild) {
        auto result = registerCodec<T>(
            std::move(key), std::move(capture),
            [rebuild = std::move(rebuild)](const SchemaArguments& args, CCallStackDebugContext&)
                -> CResult<TypedType<T>> { return TypedType<T>(std::invoke(rebuild, args)); },
            true);
        // Preserve the legacy registration's invalid-argument category.
        if (result.encounteredError())
            throw std::invalid_argument(result.getError()->what());
    }
#endif
    /// Whether a portable type key can be interpreted by this registry.
    bool hasCodec(std::string_view key) const noexcept {
        return std::any_of(m_codecs.begin(), m_codecs.end(),
                           [&](const auto& codec) { return codec.m_kind == key; });
    }
    CResult<CSchemaType> captureImpl(const CType& type, CCallStackDebugContext& ctx,
                                     bool allow_legacy = false) const {
        using Result = CResult<CSchemaType>;
        CSchemaType result;
        for (const auto& codec : m_codecs) {
            auto args = codec.m_capture(type);
            if (!args)
                continue;
            if (!result.m_kind.empty())
                LO6RS_FAIL(ctx, CError("ambiguous schema type codec"));
            auto recreated = codec.m_rebuild(*args, ctx, allow_legacy);
            if (recreated.encounteredError())
                return Result::propagateFailure(recreated);
            if (!type.equals(*recreated.value()) || !recreated.value()->equals(type))
                LO6RS_FAIL(ctx, CError("schema codec changed semantic descriptor"));
            result.m_kind = codec.m_kind;
            result.m_arguments = std::move(*args);
        }
        if (result.m_kind.empty())
            LO6RS_FAIL(ctx, CError("unsupported schema descriptor"));
        return result;
    }
    CResult<TypePtr> rebuildImpl(const CSchemaType& type, CCallStackDebugContext& ctx,
                                 bool allow_legacy = false) const {
        if (auto valid = detail::check_clean_impl(type, ctx); valid.encounteredError())
            return CResult<TypePtr>::propagateFailure(valid);
        auto codec = findImpl(type.m_kind, ctx);
        if (codec.encounteredError())
            return CResult<TypePtr>::propagateFailure(codec);
        return codec.value()->m_rebuild(type.m_arguments, ctx, allow_legacy);
    }
    Status addPropertyImpl(CRuntimeDefinedClass& cls, const CSchemaProperty& property,
                           CCallStackDebugContext& ctx, bool allow_legacy = false) const {
        if (auto valid = detail::check_clean_impl(property, ctx); valid.encounteredError())
            return valid;
        if (auto valid = detail::check_clean_impl(property.m_type, ctx); valid.encounteredError())
            return valid;
        auto name = CName::tryCreate(property.m_programmatic, property.m_human);
        if (name.encounteredError())
            return Status::propagateFailure(name);
        auto codec = findImpl(property.m_type.m_kind, ctx);
        if (codec.encounteredError())
            return Status::propagateFailure(codec);
        return codec.value()->m_add(cls, name.value(), property.m_type.m_arguments,
                                    property.m_presentation, ctx, allow_legacy);
    }
    [[nodiscard]] CResult<CSchemaType> tryCapture(const CType& type) const {
        CCallStackDebugContext ctx;
        return captureImpl(type, ctx);
    }
    [[nodiscard]] CResult<TypePtr> tryRebuild(const CSchemaType& type) const {
        CCallStackDebugContext ctx;
        return rebuildImpl(type, ctx);
    }
#if LO6RS_HAS_EXCEPTIONS
    /// @exceptionsonly
    CSchemaType capture(const CType& type) const {
        CCallStackDebugContext ctx;
        return serialization::detail::legacy_result_value(captureImpl(type, ctx, true));
    }
    /// @exceptionsonly
    TypePtr rebuild(const CSchemaType& type) const {
        CCallStackDebugContext ctx;
        return serialization::detail::legacy_result_value(rebuildImpl(type, ctx, true));
    }
    /// @exceptionsonly
    void addProperty(CRuntimeDefinedClass& cls, const CSchemaProperty& property) const {
        CCallStackDebugContext ctx;
        (void)serialization::detail::legacy_result_value(addPropertyImpl(cls, property, ctx, true));
    }
#endif
};

namespace detail {
// A caller selecting a subset must include all its context-owned ancestors.
// Keep the original context ordering and do not inspect excluded declarations.
template <class Select>
CResult<CSchemaDocument> capture_runtime_schema_if_impl(const serialization::CAssetContext& context,
                                                        const CSchemaRegistry& codecs,
                                                        Select select, CCallStackDebugContext& ctx,
                                                        bool allow_legacy) {
    // Reserve the transport class names before validating declarations, even
    // when this is the first schema operation in the process.
    (void)CSchemaDocument::GetStaticClassInfo();
    CSchemaDocument result;
    for (const auto& cls_ptr : context.classes()) {
        if (!select(*cls_ptr))
            continue;
        const auto* runtime_ptr = object_cast<const CRuntimeDefinedClass>(cls_ptr.get());
        if (!runtime_ptr || !cls_ptr->parent() || !cls_ptr->ownMethods().empty() ||
            !cls_ptr->profiles().empty() || !cls_ptr->metadataValues().empty())
            LO6RS_FAIL(ctx, CError("unsupported runtime schema declaration"));
        for (const auto* method_ptr : cls_ptr->methods())
            if (method_ptr->isRuntimeExtensible() &&
                runtime_ptr->hasRuntimeImplementation(*method_ptr))
                LO6RS_FAIL(ctx,
                           CError("runtime method implementation is not portable schema data"));
        if (auto valid = detail::check_class_name_impl(cls_ptr->name(), ctx);
            valid.encounteredError())
            return CResult<CSchemaDocument>::propagateFailure(valid);
        CSchemaClass cls;
        cls.m_programmatic = cls_ptr->name().m_programmatic;
        cls.m_human = cls_ptr->name().m_human;
        cls.m_parent = cls_ptr->parent()->name().m_programmatic;
        cls.m_bParentLocal = std::any_of(
            context.classes().begin(), context.classes().end(),
            [&](const auto& owner_ptr) { return owner_ptr.get() == cls_ptr->parent(); });
        if (cls.m_bParentLocal && !select(*cls_ptr->parent()))
            LO6RS_FAIL(ctx, CError("selected runtime schema omits local parent"));
        if (!cls.m_bParentLocal && !cls_ptr->parent()->nativeDefinition())
            LO6RS_FAIL(ctx, CError("schema parent is not a native or local class"));
        for (const auto& property : cls_ptr->ownProperties()) {
            if (!property.isRuntime() || !property.metadataValues().empty())
                LO6RS_FAIL(ctx, CError("unsupported runtime schema property"));
            CSchemaProperty declaration;
            declaration.m_programmatic = property.name().m_programmatic;
            declaration.m_human = property.name().m_human;
            declaration.m_presentation = property.presentation();
            auto type = codecs.captureImpl(property.type(), ctx, allow_legacy);
            if (type.encounteredError())
                return CResult<CSchemaDocument>::propagateFailure(type);
            declaration.m_type = type.value();
            cls.m_properties.push_back(std::move(declaration));
        }
        result.m_classes.push_back(std::move(cls));
    }
    return result;
}

#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
template <class Select>
CSchemaDocument capture_runtime_schema_if(const serialization::CAssetContext& context,
                                          const CSchemaRegistry& codecs, Select select) {
    CCallStackDebugContext ctx;
    return serialization::detail::legacy_result_value(
        capture_runtime_schema_if_impl(context, codecs, select, ctx, true));
}
#endif

} // namespace detail

/// Capture authoritative context-owned class declarations only. Compatibility
/// profiles, discovered overrides, catalogs and executable bindings are not
/// part of this version of the schema document.
inline CSchemaDocument capture_runtime_schema(const serialization::CAssetContext& context,
                                              const CSchemaRegistry& codecs) {
    return detail::capture_runtime_schema_if(context, codecs,
                                             [](const CClassInfo&) { return true; });
}

/// A trusted native bridge for a particular published native base. The file
/// supplies only its stable programmatic name, never a callable or address.
struct CSchemaNativeBase {
    const CClassInfo* m_pClass;
    RuntimeClassFactory m_factory;
};

namespace detail {
// A selected closure may reuse a previously installed local ancestor, but
// only after comparing the actual declared layout and authoritative parent.
inline bool same_runtime_declaration(const CClassInfo& existing, const CClassInfo& candidate) {
    if (!object_cast<const CRuntimeDefinedClass>(&existing) ||
        existing.parent() != candidate.parent() ||
        existing.name().m_programmatic != candidate.name().m_programmatic ||
        existing.name().m_human != candidate.name().m_human ||
        existing.ownProperties().size() != candidate.ownProperties().size())
        return false;
    for (std::size_t i = 0; i < existing.ownProperties().size(); ++i) {
        const auto& a = existing.ownProperties()[i];
        const auto& b = candidate.ownProperties()[i];
        if (!a.isRuntime() || a.name().m_programmatic != b.name().m_programmatic ||
            a.name().m_human != b.name().m_human || a.presentation() != b.presentation() ||
            !a.type().equals(b.type()) || !b.type().equals(a.type()))
            return false;
    }
    return true;
}

/// Check the schema installation boundary before opening a class transaction.
[[nodiscard]] inline CResult<std::monostate> validate_schema_installation_impl(
    const CSchemaDocument& document, const serialization::CContext& options,
    std::span<const CSchemaNativeBase> bases, CCallStackDebugContext& ctx) {
    if (document.genericData() || !document.dynamicProperties().empty())
        LO6RS_FAIL(ctx, CError("schema records cannot contain supplemental fields"));
    if (!options.knowledge().m_pAssetContext || document.m_version != 1)
        LO6RS_FAIL(ctx, CError("schema requires an asset context and supported version"));
    if (auto valid = tryValidateSchemaLimits(document, options); valid.encounteredError())
        return valid;
    for (std::size_t i = 0; i < bases.size(); ++i) {
        const auto& base = bases[i];
        if (!base.m_pClass || !base.m_factory || !base.m_pClass->nativeDefinition() ||
            !base.m_pClass->isPublished() || base.m_pClass->inspectionOnly() ||
            base.m_pClass->recoveryOnly())
            LO6RS_FAIL(ctx, CError("invalid trusted schema base"));
        for (std::size_t j = 0; j < i; ++j)
            if (bases[j].m_pClass->name().m_programmatic == base.m_pClass->name().m_programmatic)
                LO6RS_FAIL(ctx, CError("duplicate trusted schema base"));
    }
    // Validate the complete ancestry and names before invoking user codecs.
    if (options.compatibilityMode() == serialization::CompatibilityMode::STRICT ||
        options.knowledge().m_pAssetContext->frozen())
        LO6RS_FAIL(ctx,
                   CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                          "schema installation requires mutable translated or permissive context"));
    std::map<std::string, std::size_t, std::less<>> depths;
    for (const auto& declaration : document.m_classes) {
        CCallStackDebugContext::CFrame frame(
            ctx, {"validate schema class", {}, {}, declaration.m_programmatic});
        if (auto clean = check_clean_impl(declaration, ctx); clean.encounteredError())
            return clean;
        auto name = CName::tryCreate(declaration.m_programmatic, declaration.m_human);
        if (name.encounteredError())
            return CResult<std::monostate>::propagateFailure(name);
        if (auto valid = check_class_name_impl(name.value(), ctx); valid.encounteredError())
            return valid;
        std::size_t depth = 0;
        if (declaration.m_bParentLocal) {
            auto parent = depths.find(declaration.m_parent);
            if (parent == depths.end())
                LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                       "schema parent must precede its child"));
            depth = parent->second;
        } else if (std::none_of(bases.begin(), bases.end(), [&](const auto& base) {
                       return std::string_view(base.m_pClass->name().m_programmatic) ==
                              declaration.m_parent;
                   }))
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                   "schema native base not authorized"));
        if (depth >= options.limits().m_maxDepth)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_RUNTIME_DEFINITION,
                                   "schema inheritance depth limit exceeded"));
        if (!depths.emplace(declaration.m_programmatic, depth + 1).second)
            LO6RS_FAIL(ctx,
                       CError(ErrorCode::DUPLICATE_CLASS_NAME, "duplicate runtime schema class"));
        for (const auto& property : declaration.m_properties) {
            if (auto valid = check_clean_impl(property, ctx); valid.encounteredError())
                return valid;
            if (auto valid = check_clean_impl(property.m_type, ctx); valid.encounteredError())
                return valid;
        }
    }
    return std::monostate{};
}

inline CResult<std::monostate> install_runtime_schema_checked(
    const CSchemaDocument& document, const serialization::CContext& options,
    const CSchemaRegistry& codecs, std::span<const CSchemaNativeBase> bases,
    bool reuse_existing_bool, CCallStackDebugContext& ctx, bool allow_legacy) {
    using namespace serialization;
    (void)CSchemaDocument::GetStaticClassInfo();
    using Status = CResult<std::monostate>;
    if (auto valid = validate_schema_installation_impl(document, options, bases, ctx);
        valid.encounteredError())
        return valid;
    // Use the outer asset read if present; a private class inventory below
    // prevents a failed batch from leaking into that transaction.
    auto scope = serialization::detail::CAssetReadScope::tryBegin(options, allow_legacy);
    if (scope.encounteredError())
        return Status::propagateFailure(scope);
    const auto& active = scope.value()->options();
    if (active.compatibilityMode() == CompatibilityMode::STRICT ||
        options.knowledge().m_pAssetContext->frozen())
        LO6RS_FAIL(ctx,
                   CError("schema installation requires mutable translated or permissive context"));
    auto batch = serialization::detail::CAssetClassBatch::beginImpl(active, ctx);
    if (batch.encounteredError())
        return Status::propagateFailure(batch);
    struct CInstalled {
        const CClassInfo* m_pClass;
        RuntimeClassFactory m_factory;
        std::size_t m_depth;
    };
    std::map<std::string, CInstalled, std::less<>> installed;
    for (const auto& declaration : document.m_classes) {
        CInstalled parent{};
        if (declaration.m_bParentLocal) {
            parent = installed.find(declaration.m_parent)->second;
        } else {
            for (const auto& base : bases)
                if (std::string_view(base.m_pClass->name().m_programmatic) == declaration.m_parent)
                    parent = {base.m_pClass, base.m_factory, 0};
        }
        CName name{declaration.m_programmatic, declaration.m_human};
        auto cls_ptr = std::make_unique<CRuntimeDefinedClass>(std::move(name), parent.m_pClass);
        for (const auto& property : declaration.m_properties) {
            auto added = codecs.addPropertyImpl(*cls_ptr, property, ctx, allow_legacy);
            if (added.encounteredError())
                return added;
        }
        const CClassInfo* existing_ptr = nullptr;
        if (reuse_existing_bool) {
            for (const auto& owner_ptr : active.contextualClasses()) {
                if (std::string_view(owner_ptr->name().m_programmatic) !=
                        declaration.m_programmatic &&
                    std::string_view(owner_ptr->name().m_human) != declaration.m_human)
                    continue;
                if (existing_ptr || !same_runtime_declaration(*owner_ptr, *cls_ptr))
                    LO6RS_FAIL(ctx, CError("conflicting existing runtime schema class"));
                existing_ptr = owner_ptr.get();
            }
        }
        if (!existing_ptr) {
            auto added = batch.value()->addClassImpl(std::move(cls_ptr), parent.m_factory, ctx,
                                                     allow_legacy);
            if (added.encounteredError())
                return Status::propagateFailure(added);
            existing_ptr = added.value();
        }
        installed.emplace(declaration.m_programmatic,
                          CInstalled{existing_ptr, parent.m_factory, parent.m_depth + 1});
    }
    if (auto committed = batch.value()->commitImpl(ctx); committed.encounteredError())
        return committed;
    scope.value()->commit();
    return std::monostate{};
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void install_runtime_schema_impl(const CSchemaDocument& document,
                                        const serialization::CContext& options,
                                        const CSchemaRegistry& codecs,
                                        std::span<const CSchemaNativeBase> bases,
                                        bool reuse_existing_bool) {
    CCallStackDebugContext ctx;
    (void)serialization::detail::legacy_result_value(install_runtime_schema_checked(
        document, options, codecs, bases, reuse_existing_bool, ctx, true));
}
#endif

} // namespace detail

/// Check structural installation prerequisites without constructing classes.
[[nodiscard]] inline CResult<std::monostate>
tryValidateSchemaInstallation(const CSchemaDocument& document,
                              const serialization::CContext& options,
                              std::span<const CSchemaNativeBase> bases) {
    CCallStackDebugContext ctx;
    return detail::validate_schema_installation_impl(document, options, bases, ctx);
}

/// Install an entire topologically ordered schema in a class-only savepoint.
/// A child can refer only to an earlier local record or an allowlisted native
/// base. A successful nested batch is visible to the enclosing asset read;
/// only its outermost successful operation publishes to the asset context.
[[nodiscard]] inline CResult<std::monostate>
tryInstallRuntimeSchema(const CSchemaDocument& document, const serialization::CContext& options,
                        const CSchemaRegistry& codecs, std::span<const CSchemaNativeBase> bases) {
    CCallStackDebugContext ctx;
    return detail::install_runtime_schema_checked(document, options, codecs, bases, false, ctx,
                                                  false);
}
[[nodiscard]] inline CResult<CSchemaDocument>
tryCaptureRuntimeSchema(const serialization::CAssetContext& context,
                        const CSchemaRegistry& codecs) {
    CCallStackDebugContext ctx;
    return detail::capture_runtime_schema_if_impl(
        context, codecs, [](const CClassInfo&) { return true; }, ctx, false);
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline void install_runtime_schema(const CSchemaDocument& document,
                                   const serialization::CContext& options,
                                   const CSchemaRegistry& codecs,
                                   std::span<const CSchemaNativeBase> bases) {
    detail::install_runtime_schema_impl(document, options, codecs, bases, false);
}
#endif
} // namespace lo6rs::schema
