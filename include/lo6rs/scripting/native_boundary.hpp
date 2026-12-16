/** @file
 * @brief Explicit interoperability with ILCPL's neutral value/callable ABI.
 */
#pragma once
#include <lo6rs/scripting/session.hpp>
#include <cmath>
#include <limits>

namespace lo6rs::scripting {
/// Project a legacy value onto the common neutral subset. The result retains
/// the existing guarded object identity, not a new borrowed or owning entry.
/// Arrays and list tokens have no neutral equivalent; do not flatten them.
inline CResult<ilcpl::BoundaryValue>
try_to_native_boundary(const CSession& session, const CValue& value,
                       std::pmr::memory_resource* resource_ptr = memory::resource()) {
    CCallStackDebugContext ctx;
    if (std::holds_alternative<std::monostate>(value))
        return ilcpl::BoundaryValue{ilcpl::CNull{}};
    if (const auto* boolean_ptr = std::get_if<bool>(&value))
        return ilcpl::BoundaryValue{*boolean_ptr};
    if (const auto* number_ptr = std::get_if<double>(&value)) {
        if (!std::isfinite(*number_ptr))
            LO6RS_FAIL(ctx, CError("nonfinite script number"));
        return ilcpl::BoundaryValue{ilcpl::CNumber{static_cast<long double>(*number_ptr), {}}};
    }
    if (const auto* text_ptr = std::get_if<std::string>(&value))
        return ilcpl::BoundaryValue{std::pmr::string(*text_ptr, resource_ptr)};
    if (const auto* token_ptr = std::get_if<CObjectToken>(&value)) {
        const auto handle = session.tryNativeHandle(*token_ptr);
        if (handle.encounteredError())
            return CResult<ilcpl::BoundaryValue>::propagateFailure(handle);
        return ilcpl::BoundaryValue{handle.value()};
    }
    LO6RS_FAIL(ctx, CError("script value has no neutral boundary representation"));
}

/// Explicitly project a neutral value into the legacy protocol. Numeric
/// category/width preferences are not represented there. Reject nonfinite,
/// out-of-safe-range integer and inexact floating results instead of silently
/// rounding them. Enum and callable identities require their own explicit API.
inline CResult<CValue> try_from_native_boundary(const CSession& session,
                                                const ilcpl::BoundaryValue& value) {
    CCallStackDebugContext ctx;
    if (std::holds_alternative<ilcpl::CNull>(value))
        return CValue{};
    if (const auto* boolean_ptr = std::get_if<bool>(&value))
        return CValue{*boolean_ptr};
    if (const auto* number_ptr = std::get_if<ilcpl::CNumber>(&value))
        return std::visit(
            [&](auto number) -> CResult<CValue> {
                using Number = decltype(number);
                if constexpr (std::integral<Number>) {
                    constexpr std::uint64_t MAX_SAFE = 9007199254740991ULL;
                    if constexpr (std::signed_integral<Number>) {
                        if (number < -static_cast<std::int64_t>(MAX_SAFE))
                            LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                                   "native integer exceeds script range"));
                    }
                    if (number > static_cast<Number>(MAX_SAFE))
                        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                               "native integer exceeds script range"));
                    return CValue{static_cast<double>(number)};
                } else {
                    if (!std::isfinite(number) ||
                        std::abs(number) > std::numeric_limits<double>::max())
                        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                               "native number exceeds script range"));
                    const auto projected = static_cast<double>(number);
                    if (static_cast<Number>(projected) != number)
                        LO6RS_FAIL(ctx, CError(ErrorCode::PROPERTY_RANGE_VIOLATION,
                                               "native number not exactly representable"));
                    return CValue{projected};
                }
            },
            number_ptr->m_storage);
    if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
        return CValue{std::string(*text_ptr)};
    if (const auto* handle_ptr = std::get_if<ilcpl::CObjectHandle>(&value)) {
        const auto token = session.tryNativeToken(*handle_ptr);
        if (token.encounteredError())
            return CResult<CValue>::propagateFailure(token);
        return CValue{token.value()};
    }
    LO6RS_FAIL(ctx, CError("native value has no legacy boundary representation"));
}

#if LO6RS_HAS_EXCEPTIONS
namespace detail {
/// @exceptionsonly
template <class T> T legacy_boundary_value(CResult<T> result) {
    if (const auto* error_ptr = result.getError()) {
        if (error_ptr->code() == ErrorCode::PROPERTY_RANGE_VIOLATION)
            throw std::out_of_range(error_ptr->what());
        if (error_ptr->code() == ErrorCode::EXPIRED_SCRIPT_OBJECT ||
            error_ptr->code() == ErrorCode::NATIVE_INVOCATION_FAILED)
            throw std::runtime_error(error_ptr->what());
        throw std::invalid_argument(error_ptr->what());
    }
    return ::lo6rs::detail::take_fresh_success(std::move(result));
}
} // namespace detail
/// @exceptionsonly
inline ilcpl::BoundaryValue
to_native_boundary(const CSession& session, const CValue& value,
                   std::pmr::memory_resource* resource_ptr = memory::resource()) {
    return detail::legacy_boundary_value(try_to_native_boundary(session, value, resource_ptr));
}
/// @exceptionsonly
inline CValue from_native_boundary(const CSession& session, const ilcpl::BoundaryValue& value) {
    return detail::legacy_boundary_value(try_from_native_boundary(session, value));
}
#endif

/// Invoke a retained neutral target with script arguments. No callback runs
/// after failed argument conversion. An empty return maps to script null.
inline CResult<CValue> try_invoke_native(CSession& session, const ilcpl::CCallableHandle& handle,
                                         const Array& arguments) {
    CCallStackDebugContext ctx;
    auto execution = session.nativeObjectRegistry().execution();
    std::pmr::vector<ilcpl::BoundaryValue> converted(memory::resource());
    converted.reserve(arguments.size());
    for (const auto& argument : arguments) {
        auto value = try_to_native_boundary(session, argument);
        if (value.encounteredError())
            return CResult<CValue>::propagateFailure(
                value, {"convert native argument " + std::to_string(converted.size())});
        converted.push_back(::lo6rs::detail::take_fresh_success(std::move(value)));
    }
    const auto result = ilcpl::try_invoke_callable(handle, converted, memory::resource());
    if (const auto* error_ptr = result.getError()) {
        std::string operation = "invoke native callable";
        if (const auto index = error_ptr->argumentIndex())
            operation += " argument " + std::to_string(*index);
        CCallStackDebugContext::CFrame frame(ctx, {std::move(operation)});
        LO6RS_FAIL(ctx, CError(ErrorCode::NATIVE_INVOCATION_FAILED,
                               error_ptr->message().value_or(
                                   ilcpl::invocation_error_message(error_ptr->code()))));
    }
    if (!result.value())
        return CValue{};
    return try_from_native_boundary(session, *result.value());
}

/// Export a script callable to an ordinary neutral ILCPL callable. The session
/// is weakly retained; the original engine lease remains owned by the closure.
/// Conversion failure is reported separately from script execution failure.
inline ilcpl::CCallableHandle export_native_callable(const std::shared_ptr<CSession>& session_ptr,
                                                     CSession::Callable callable) {
    if (!session_ptr || !callable)
        throw std::invalid_argument("native callable export requires a session and callable");
    auto handle = ilcpl::make_callable(
        [weak_ptr = std::weak_ptr(session_ptr), callable = std::move(callable)](
            std::span<const ilcpl::BoundaryValue> arguments,
            std::pmr::memory_resource* resource_ptr) -> ilcpl::CInvocationResult {
            auto active_ptr = weak_ptr.lock();
            if (!active_ptr)
                return {
                    {}, ilcpl::InvocationError::INVALID_CALLABLE, {}, ilcpl::ConversionError::NONE};
            auto execution = active_ptr->nativeObjectRegistry().execution();
            Array converted;
            converted.reserve(arguments.size());
            for (std::size_t i = 0; i < arguments.size(); ++i) {
                auto value = try_from_native_boundary(*active_ptr, arguments[i]);
                if (const auto* error_ptr = value.getError())
                    return {{},
                            ilcpl::InvocationError::ARGUMENT_CONVERSION,
                            i,
                            ilcpl::ConversionError::INCOMPATIBLE,
                            std::pmr::string(error_ptr->what(), resource_ptr)};
                converted.push_back(::lo6rs::detail::take_fresh_success(std::move(value)));
            }
            CValue result;
#if LO6RS_HAS_EXCEPTIONS
            try {
#endif
                result = callable(converted);
#if LO6RS_HAS_EXCEPTIONS
            } catch (const std::exception& error) {
                return {{},
                        ilcpl::InvocationError::SCRIPT_EXCEPTION,
                        {},
                        ilcpl::ConversionError::NONE,
                        std::pmr::string(error.what(), resource_ptr)};
            } catch (...) {
                return {
                    {}, ilcpl::InvocationError::SCRIPT_EXCEPTION, {}, ilcpl::ConversionError::NONE};
            }
#endif
            auto returned = try_to_native_boundary(*active_ptr, result, resource_ptr);
            if (const auto* error_ptr = returned.getError())
                return {{},
                        ilcpl::InvocationError::RETURN_CONVERSION,
                        {},
                        ilcpl::ConversionError::INCOMPATIBLE,
                        std::pmr::string(error_ptr->what(), resource_ptr)};
            return {::lo6rs::detail::take_fresh_success(std::move(returned)),
                    ilcpl::InvocationError::NONE,
                    {},
                    ilcpl::ConversionError::NONE};
        },
        memory::resource());
    if (!handle)
        throw std::overflow_error("callable identity exhausted");
    return handle;
}

/// Import a neutral callable into a legacy engine host function. A successful
/// void result maps to the legacy null alternative. A structured failure
/// becomes the adapter's ordinary native exception and never a valid result.
inline CSession::Callable import_native_callable(const std::shared_ptr<CSession>& session_ptr,
                                                 ilcpl::CCallableHandle handle) {
    if (!session_ptr || !handle)
        throw std::invalid_argument("native callable import requires a session and callable");
    return CSession::retainCallable([weak_ptr = std::weak_ptr(session_ptr),
                                     handle = std::move(handle)](const Array& arguments) -> CValue {
        auto active_ptr = weak_ptr.lock();
        if (!active_ptr)
            throw std::runtime_error("native callable session expired");
        return detail::legacy_boundary_value(try_invoke_native(*active_ptr, handle, arguments));
    });
}
} // namespace lo6rs::scripting
