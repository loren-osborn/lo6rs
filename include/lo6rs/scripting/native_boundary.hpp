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
inline ilcpl::BoundaryValue
to_native_boundary(const CSession& session, const CValue& value,
                   std::pmr::memory_resource* resource_ptr = memory::resource()) {
    if (std::holds_alternative<std::monostate>(value))
        return ilcpl::CNull{};
    if (const auto* boolean_ptr = std::get_if<bool>(&value))
        return *boolean_ptr;
    if (const auto* number_ptr = std::get_if<double>(&value)) {
        if (!std::isfinite(*number_ptr))
            throw std::invalid_argument("nonfinite script number");
        return ilcpl::CNumber{static_cast<long double>(*number_ptr), {}};
    }
    if (const auto* text_ptr = std::get_if<std::string>(&value))
        return std::pmr::string(*text_ptr, resource_ptr);
    if (const auto* token_ptr = std::get_if<CObjectToken>(&value))
        return session.nativeHandle(*token_ptr);
    throw std::invalid_argument("script value has no neutral boundary representation");
}

/// Explicitly project a neutral value into the legacy protocol. Numeric
/// category/width preferences are not represented there. Reject nonfinite,
/// out-of-safe-range integer and inexact floating results instead of silently
/// rounding them. Enum and callable identities require their own explicit API.
inline CValue from_native_boundary(const CSession& session, const ilcpl::BoundaryValue& value) {
    if (std::holds_alternative<ilcpl::CNull>(value))
        return {};
    if (const auto* boolean_ptr = std::get_if<bool>(&value))
        return *boolean_ptr;
    if (const auto* number_ptr = std::get_if<ilcpl::CNumber>(&value))
        return std::visit(
            [](auto number) -> CValue {
                using Number = decltype(number);
                if constexpr (std::integral<Number>) {
                    constexpr std::uint64_t MAX_SAFE = 9007199254740991ULL;
                    if constexpr (std::signed_integral<Number>) {
                        if (number < -static_cast<std::int64_t>(MAX_SAFE))
                            throw std::out_of_range("native integer exceeds script range");
                    }
                    if (number > static_cast<Number>(MAX_SAFE))
                        throw std::out_of_range("native integer exceeds script range");
                    return static_cast<double>(number);
                } else {
                    if (!std::isfinite(number) ||
                        std::abs(number) > std::numeric_limits<double>::max())
                        throw std::out_of_range("native number exceeds script range");
                    const auto projected = static_cast<double>(number);
                    if (static_cast<Number>(projected) != number)
                        throw std::out_of_range("native number not exactly representable");
                    return projected;
                }
            },
            number_ptr->m_storage);
    if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
        return std::string(*text_ptr);
    if (const auto* handle_ptr = std::get_if<ilcpl::CObjectHandle>(&value))
        return session.nativeToken(*handle_ptr);
    throw std::invalid_argument("native value has no legacy boundary representation");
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
                try {
                    converted.push_back(from_native_boundary(*active_ptr, arguments[i]));
                } catch (const std::exception& error) {
                    return {{},
                            ilcpl::InvocationError::ARGUMENT_CONVERSION,
                            i,
                            ilcpl::ConversionError::INCOMPATIBLE,
                            std::pmr::string(error.what(), resource_ptr)};
                }
            }
            CValue result;
            try {
                result = callable(converted);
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
            try {
                return {to_native_boundary(*active_ptr, result, resource_ptr),
                        ilcpl::InvocationError::NONE,
                        {},
                        ilcpl::ConversionError::NONE};
            } catch (const std::exception& error) {
                return {{},
                        ilcpl::InvocationError::RETURN_CONVERSION,
                        {},
                        ilcpl::ConversionError::INCOMPATIBLE,
                        std::pmr::string(error.what(), resource_ptr)};
            }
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
        auto execution = active_ptr->nativeObjectRegistry().execution();
        std::pmr::vector<ilcpl::BoundaryValue> converted(memory::resource());
        converted.reserve(arguments.size());
        for (const auto& value : arguments)
            converted.push_back(to_native_boundary(*active_ptr, value));
        auto result = ilcpl::invoke_callable(handle, converted, memory::resource());
        if (!result)
            throw std::runtime_error(result.m_message
                                         ? result.m_message->c_str()
                                         : ilcpl::invocation_error_message(result.m_error));
        return result.m_value ? from_native_boundary(*active_ptr, *result.m_value) : CValue{};
    });
}
} // namespace lo6rs::scripting
