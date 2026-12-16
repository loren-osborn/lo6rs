/** @file
 * @brief Lazy reflected class definitions for diagnostics and captured frames.
 * Narrow error construction and native casting require neither this header
 * nor an application metadata or allocation provider.
 */
#pragma once
#include <lo6rs/reflection/registry.hpp>
#include <lo6rs/reflection/scalar_types.hpp>
#include <lo6rs/reflection/object_references.hpp>
#include <lo6rs/reflection/enumeration.hpp>
#include <lo6rs/reflection/optional.hpp>
#include <lo6rs/formats/primitive_read.hpp>

namespace lo6rs::detail {
struct CErrorReflectionBuilder {
    template <class T, class Configure>
    static const CClassInfo& define(CName name, const CClassInfo& (*parent)(),
                                    Configure configure) {
        std::lock_guard lock(native_class_build_mutex());
        static std::optional<CNormalClassInfo> storage;
        static CNormalClassInfo* info_ptr = nullptr;
        if (info_ptr)
            return *info_ptr;
        CStaticClassBuild guard{storage, info_ptr};
        guard.construct(std::move(name), parent, &T::GetStaticClassInfo);
        info_ptr->setFactory<T>();
        configure(*info_ptr);
        register_builtin_class(*info_ptr);
        guard.complete();
        return *info_ptr;
    }
    template <class T, class Next>
    static CType::OperationResult checkAcyclicImpl(const T& object,
                                                   const std::shared_ptr<const T>& next_ptr,
                                                   Next next, CCallStackDebugContext& ctx) {
        const T* slow_ptr = next_ptr.get();
        const T* fast_ptr = slow_ptr;
        while (slow_ptr) {
            if (slow_ptr == &object)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN, "cyclic diagnostic chain"));
            slow_ptr = next(*slow_ptr);
            if (fast_ptr)
                fast_ptr = next(*fast_ptr);
            if (fast_ptr)
                fast_ptr = next(*fast_ptr);
            if (slow_ptr && slow_ptr == fast_ptr)
                LO6RS_FAIL(ctx,
                           CError(ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN, "cyclic diagnostic chain"));
        }
        return std::monostate{};
    }
    static TypedType<ErrorCode> codeType() {
        return enum_type<ErrorCode>({
            {ErrorCode::UNSPECIFIED, {"UNSPECIFIED", "UNSPECIFIED"}},
            {ErrorCode::UNEXPECTED_END_OF_INPUT,
             {"UNEXPECTED_END_OF_INPUT", "UNEXPECTED_END_OF_INPUT"}},
            {ErrorCode::INPUT_FAILURE, {"INPUT_FAILURE", "INPUT_FAILURE"}},
            {ErrorCode::INVALID_STREAM_CONFIGURATION,
             {"INVALID_STREAM_CONFIGURATION", "INVALID_STREAM_CONFIGURATION"}},
            {ErrorCode::INVALID_BOOLEAN, {"INVALID_BOOLEAN", "INVALID_BOOLEAN"}},
            {ErrorCode::VARINT_OVERFLOW, {"VARINT_OVERFLOW", "VARINT_OVERFLOW"}},
            {ErrorCode::NONCANONICAL_VARINT, {"NONCANONICAL_VARINT", "NONCANONICAL_VARINT"}},
            {ErrorCode::BINARY_VERSION_OUT_OF_RANGE,
             {"BINARY_VERSION_OUT_OF_RANGE", "BINARY_VERSION_OUT_OF_RANGE"}},
            {ErrorCode::BINARY_VERSION_MISMATCH,
             {"BINARY_VERSION_MISMATCH", "BINARY_VERSION_MISMATCH"}},
            {ErrorCode::STRING_LIMIT_EXCEEDED, {"STRING_LIMIT_EXCEEDED", "STRING_LIMIT_EXCEEDED"}},
            {ErrorCode::INVALID_TEXT_DELIMITER,
             {"INVALID_TEXT_DELIMITER", "INVALID_TEXT_DELIMITER"}},
            {ErrorCode::INVALID_TEXT_ESCAPE, {"INVALID_TEXT_ESCAPE", "INVALID_TEXT_ESCAPE"}},
            {ErrorCode::UNESCAPED_CONTROL_CHARACTER,
             {"UNESCAPED_CONTROL_CHARACTER", "UNESCAPED_CONTROL_CHARACTER"}},
            {ErrorCode::TEXT_TOKEN_LIMIT_EXCEEDED,
             {"TEXT_TOKEN_LIMIT_EXCEEDED", "TEXT_TOKEN_LIMIT_EXCEEDED"}},
            {ErrorCode::MISSING_TEXT_TOKEN, {"MISSING_TEXT_TOKEN", "MISSING_TEXT_TOKEN"}},
            {ErrorCode::INVALID_TEXT_NUMBER, {"INVALID_TEXT_NUMBER", "INVALID_TEXT_NUMBER"}},
            {ErrorCode::OUTPUT_FAILURE, {"OUTPUT_FAILURE", "OUTPUT_FAILURE"}},
            {ErrorCode::OUTPUT_SIZE_EXCEEDED, {"OUTPUT_SIZE_EXCEEDED", "OUTPUT_SIZE_EXCEEDED"}},
            {ErrorCode::OPAQUE_CONTEXT_RESTRICTED,
             {"OPAQUE_CONTEXT_RESTRICTED", "OPAQUE_CONTEXT_RESTRICTED"}},
            {ErrorCode::NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT,
             {"NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT", "NATIVE_OVERRIDE_REQUIRES_TYPED_EDIT"}},
            {ErrorCode::UNKNOWN_PROPERTY, {"UNKNOWN_PROPERTY", "UNKNOWN_PROPERTY"}},
            {ErrorCode::TEXT_NUMBER_OUTPUT_FAILED,
             {"TEXT_NUMBER_OUTPUT_FAILED", "TEXT_NUMBER_OUTPUT_FAILED"}},
            {ErrorCode::INVALID_TEXT_NAME, {"INVALID_TEXT_NAME", "INVALID_TEXT_NAME"}},
            {ErrorCode::MISSING_TEXT_NAME, {"MISSING_TEXT_NAME", "MISSING_TEXT_NAME"}},
            {ErrorCode::INVALID_OBJECT_IDENTITY,
             {"INVALID_OBJECT_IDENTITY", "INVALID_OBJECT_IDENTITY"}},
            {ErrorCode::INVALID_INTEGER_SHAPE, {"INVALID_INTEGER_SHAPE", "INVALID_INTEGER_SHAPE"}},
            {ErrorCode::INVALID_INTEGER_REPRESENTATION,
             {"INVALID_INTEGER_REPRESENTATION", "INVALID_INTEGER_REPRESENTATION"}},
            {ErrorCode::INTEGER_WIDTH_EXCEEDED,
             {"INTEGER_WIDTH_EXCEEDED", "INTEGER_WIDTH_EXCEEDED"}},
            {ErrorCode::INVALID_REFLECTION_NAME,
             {"INVALID_REFLECTION_NAME", "INVALID_REFLECTION_NAME"}},
            {ErrorCode::INVALID_METADATA_DEFINITION,
             {"INVALID_METADATA_DEFINITION", "INVALID_METADATA_DEFINITION"}},
            {ErrorCode::DUPLICATE_METADATA_DEFINITION,
             {"DUPLICATE_METADATA_DEFINITION", "DUPLICATE_METADATA_DEFINITION"}},
            {ErrorCode::MISSING_METADATA_VALUE,
             {"MISSING_METADATA_VALUE", "MISSING_METADATA_VALUE"}},
            {ErrorCode::INVALID_METADATA_KEY, {"INVALID_METADATA_KEY", "INVALID_METADATA_KEY"}},
            {ErrorCode::INVALID_EXACT_NUMERIC_EVIDENCE,
             {"INVALID_EXACT_NUMERIC_EVIDENCE", "INVALID_EXACT_NUMERIC_EVIDENCE"}},
            {ErrorCode::INVALID_BYTE_REGION, {"INVALID_BYTE_REGION", "INVALID_BYTE_REGION"}},
            {ErrorCode::DIGEST_REGION_LIMIT, {"DIGEST_REGION_LIMIT", "DIGEST_REGION_LIMIT"}},
            {ErrorCode::INVALID_DIGEST_ALGORITHM,
             {"INVALID_DIGEST_ALGORITHM", "INVALID_DIGEST_ALGORITHM"}},
            {ErrorCode::INVALID_UNKNOWN_CLASS_DEFINITION,
             {"INVALID_UNKNOWN_CLASS_DEFINITION", "INVALID_UNKNOWN_CLASS_DEFINITION"}},
            {ErrorCode::METADATA_CAPTURE_LIMIT,
             {"METADATA_CAPTURE_LIMIT", "METADATA_CAPTURE_LIMIT"}},
            {ErrorCode::UNSUPPORTED_PROPERTY_OPERATION,
             {"UNSUPPORTED_PROPERTY_OPERATION", "UNSUPPORTED_PROPERTY_OPERATION"}},
            {ErrorCode::INVALID_PROPERTY_STORAGE,
             {"INVALID_PROPERTY_STORAGE", "INVALID_PROPERTY_STORAGE"}},
            {ErrorCode::INVALID_BOXED_PROPERTY_TYPE,
             {"INVALID_BOXED_PROPERTY_TYPE", "INVALID_BOXED_PROPERTY_TYPE"}},
            {ErrorCode::PROPERTY_RANGE_VIOLATION,
             {"PROPERTY_RANGE_VIOLATION", "PROPERTY_RANGE_VIOLATION"}},
            {ErrorCode::DUPLICATE_ASSOCIATIVE_KEY,
             {"DUPLICATE_ASSOCIATIVE_KEY", "DUPLICATE_ASSOCIATIVE_KEY"}},
            {ErrorCode::INVALID_COMPATIBILITY_PROFILE,
             {"INVALID_COMPATIBILITY_PROFILE", "INVALID_COMPATIBILITY_PROFILE"}},
            {ErrorCode::UNKNOWN_COMPATIBILITY_PROFILE,
             {"UNKNOWN_COMPATIBILITY_PROFILE", "UNKNOWN_COMPATIBILITY_PROFILE"}},
            {ErrorCode::CLASS_DEFINITION_PUBLISHED,
             {"CLASS_DEFINITION_PUBLISHED", "CLASS_DEFINITION_PUBLISHED"}},
            {ErrorCode::UNKNOWN_METHOD, {"UNKNOWN_METHOD", "UNKNOWN_METHOD"}},
            {ErrorCode::AMBIGUOUS_METHOD, {"AMBIGUOUS_METHOD", "AMBIGUOUS_METHOD"}},
            {ErrorCode::INVALID_RUNTIME_DEFINITION,
             {"INVALID_RUNTIME_DEFINITION", "INVALID_RUNTIME_DEFINITION"}},
            {ErrorCode::DUPLICATE_CLASS_NAME, {"DUPLICATE_CLASS_NAME", "DUPLICATE_CLASS_NAME"}},
            {ErrorCode::RESOURCE_RETENTION_OVERFLOW,
             {"RESOURCE_RETENTION_OVERFLOW", "RESOURCE_RETENTION_OVERFLOW"}},
            {ErrorCode::INVALID_RESOURCE_OPERATION,
             {"INVALID_RESOURCE_OPERATION", "INVALID_RESOURCE_OPERATION"}},
            {ErrorCode::CYCLIC_DIAGNOSTIC_CHAIN,
             {"CYCLIC_DIAGNOSTIC_CHAIN", "CYCLIC_DIAGNOSTIC_CHAIN"}},
            {ErrorCode::INVALID_GRAPH_ENVELOPE,
             {"INVALID_GRAPH_ENVELOPE", "INVALID_GRAPH_ENVELOPE"}},
            {ErrorCode::UNKNOWN_GRAPH_CLASS, {"UNKNOWN_GRAPH_CLASS", "UNKNOWN_GRAPH_CLASS"}},
            {ErrorCode::REJECTED_GRAPH_CLASS, {"REJECTED_GRAPH_CLASS", "REJECTED_GRAPH_CLASS"}},
            {ErrorCode::INVALID_OBJECT_FACTORY_RESULT,
             {"INVALID_OBJECT_FACTORY_RESULT", "INVALID_OBJECT_FACTORY_RESULT"}},
            {ErrorCode::INVALID_DOCUMENT_CONSTRUCTION,
             {"INVALID_DOCUMENT_CONSTRUCTION", "INVALID_DOCUMENT_CONSTRUCTION"}},
            {ErrorCode::NATIVE_INVOCATION_FAILED,
             {"NATIVE_INVOCATION_FAILED", "NATIVE_INVOCATION_FAILED"}},
            {ErrorCode::EXPIRED_SCRIPT_OBJECT, {"EXPIRED_SCRIPT_OBJECT", "EXPIRED_SCRIPT_OBJECT"}},
        });
    }
    static const CClassInfo& contextInfo() {
        return define<CErrorContext>(
            {"lo6rs::CErrorContext", "Error Context"}, &CObject::GetStaticClassInfo,
            [](CClassInfo& info) {
                info.addProperty({"operation", "Operation"}, &CErrorContext::m_operation,
                                 value_type<std::string>());
                info.addProperty({"bytesConsumed", "Bytes Consumed"},
                                 &CErrorContext::m_bytesConsumed,
                                 optional_type<std::size_t>(integer_type<std::size_t>()));
                info.addProperty({"fieldName", "Field Name"}, &CErrorContext::m_fieldName,
                                 value_type<std::string>());
                info.addProperty({"className", "Class Name"}, &CErrorContext::m_className,
                                 value_type<std::string>());
                auto inner_type = shared_object_type<const CErrorContext>();
                // A real recursive type query exercises the provisional slot.
                if (inner_type->referencedClass() != &info)
                    std::terminate();
                info.addManagedProperty(
                    {"inner", "Inner Context"}, &CErrorContext::m_pInner, std::move(inner_type),
                    [](CErrorContext& object, const std::shared_ptr<const CErrorContext>& next_ptr,
                       CCallStackDebugContext& ctx) -> CType::OperationResult {
                        const auto checked = checkAcyclicImpl(
                            object, next_ptr,
                            [](const CErrorContext& context) { return context.m_pInner.get(); },
                            ctx);
                        if (checked.encounteredError())
                            return checked;
                        object.m_pInner = next_ptr;
                        return std::monostate{};
                    });
            });
    }
    static const CClassInfo& errorInfo() {
        return define<CError>(
            {"lo6rs::CError", "Error"}, &CObject::GetStaticClassInfo, [](CClassInfo& info) {
                info.addProperty({"message", "Message"}, &CError::m_message,
                                 value_type<std::string>());
                info.addProperty({"code", "Code"}, &CError::m_code, codeType());
                info.addProperty({"context", "Context"}, &CError::m_pContext,
                                 shared_object_type<const CErrorContext>());
                auto cause_type = shared_object_type<const CError>();
                if (cause_type->referencedClass() != &info)
                    std::terminate();
                info.addManagedProperty(
                    {"cause", "Cause"}, &CError::m_pCause, std::move(cause_type),
                    [](CError& error, const std::shared_ptr<const CError>& cause_ptr,
                       CCallStackDebugContext& ctx) -> CType::OperationResult {
                        const auto checked = checkAcyclicImpl(
                            error, cause_ptr, [](const CError& cause) { return cause.cause(); },
                            ctx);
                        if (checked.encounteredError())
                            return checked;
                        error.m_pCause = cause_ptr;
                        return std::monostate{};
                    });
            });
    }
    static const CClassInfo& invalidBooleanInfo() {
        using Error = serialization::CInvalidBooleanError;
        return define<Error>({"lo6rs::CInvalidBooleanError", "Invalid Boolean Error"},
                             &CError::GetStaticClassInfo, [](CClassInfo& info) {
                                 info.addProperty({"stored", "Stored Byte"}, &Error::m_stored,
                                                  integer_type<unsigned char>());
                             });
    }
};
} // namespace lo6rs::detail

namespace lo6rs {
/// Transitional hook installation, also performed by this header's startup registrar.
/// Kept for source compatibility while narrow diagnostic linkage is separated.
inline void enable_error_reflection() noexcept {
    detail::g_pErrorClassAccessor<CErrorContext> = &detail::CErrorReflectionBuilder::contextInfo;
    detail::g_pErrorClassAccessor<CError> = &detail::CErrorReflectionBuilder::errorInfo;
    detail::g_pErrorClassAccessor<serialization::CInvalidBooleanError> =
        &detail::CErrorReflectionBuilder::invalidBooleanInfo;
}
/// Register all built-in diagnostic classes for reconstruction of persisted
/// errors, even if no error of the relevant type has yet been inspected.
inline void initialize_error_reflection() {
    enable_error_reflection();
    (void)CErrorContext::GetStaticClassInfo();
    (void)CError::GetStaticClassInfo();
    (void)serialization::CInvalidBooleanError::GetStaticClassInfo();
}
namespace detail {
// Match the native class macro's startup registration contract in programs
// that include the complete diagnostic reflection implementation.
[[maybe_unused]] inline const bool ERROR_CLASS_REGISTRATION =
    ((void)initialize_error_reflection(), true);
} // namespace detail
} // namespace lo6rs
