#pragma once

#include <ilcpl/native_function.hpp>

#include <vector>

namespace ilcpl {

/// A candidate in one exposed overload set. Defaults correspond to the trailing
/// parameters. Their storage must remain alive and unchanged through resolution
/// and invocation. C++ default expressions are not automatically discoverable.
struct COverloadCandidate {
    CFunction function;
    std::span<const BoundaryValue> trailing_defaults{};
};

struct CCandidateRejection {
    std::size_t candidate_index;
    InvocationError error;
    std::optional<std::size_t> argument_index;
    ConversionError conversion_error = ConversionError::NONE;
};

struct COverloadResolution {
    std::pmr::vector<std::size_t> best_candidates;
    std::pmr::vector<CCandidateRejection> rejected;
    InvocationError error = InvocationError::NONE;

    explicit COverloadResolution(std::pmr::memory_resource* resource)
        : best_candidates(resource), rejected(resource) {}
    [[nodiscard]] explicit operator bool() const noexcept {
        return error == InvocationError::NONE;
    }
    [[nodiscard]] std::optional<std::size_t> selected() const noexcept {
        if (*this && best_candidates.size() == 1)
            return best_candidates.front();
        return {};
    }
};

namespace overload_detail {
struct CViableCandidate {
    std::size_t index;
    std::pmr::vector<CArgumentScore> scores;
};

// A better overload is no worse for every supplied argument and strictly
// better for at least one. Defaults are checked, but do not break ties.
inline bool dominates(const CViableCandidate& left, const CViableCandidate& right) noexcept {
    bool better = false;
    for (std::size_t i = 0; i < left.scores.size(); ++i) {
        if (left.scores[i] > right.scores[i])
            return false;
        better = better || left.scores[i] < right.scores[i];
    }
    return better;
}

inline BoundaryValue copy_value(const BoundaryValue& value, std::pmr::memory_resource* resource) {
    if (const auto* text = std::get_if<std::pmr::string>(&value))
        return std::pmr::string(*text, resource);
    return value;
}
} // namespace overload_detail

/// Assess candidates without executing any registered function. The candidate
/// indices refer to the supplied span. A result with multiple undominated
/// candidates is ambiguous, regardless of registration order or return type.
namespace overload_detail {
template <class Candidate, class ReceiverMatch>
[[nodiscard]] COverloadResolution
resolve_candidates(std::span<const Candidate> candidates, std::span<const BoundaryValue> arguments,
                   CConversionPolicy policy, std::pmr::memory_resource* resource,
                   ReceiverMatch receiver_match) {
    COverloadResolution result(resource);
    std::pmr::vector<overload_detail::CViableCandidate> viable(resource);
    for (std::size_t c = 0; c < candidates.size(); ++c) {
        const auto& candidate = candidates[c];
        const auto count = candidate.function.signature().parameters.size();
        const auto defaults = candidate.trailing_defaults.size();
        if (defaults > count || arguments.size() > count || arguments.size() < count - defaults) {
            result.rejected.push_back({c, InvocationError::WRONG_ARITY, {}});
            continue;
        }
        overload_detail::CViableCandidate current{c, std::pmr::vector<CArgumentScore>(resource)};
        current.scores.reserve(arguments.size());
        if (const auto receiver = receiver_match(candidate)) {
            if (!*receiver) {
                result.rejected.push_back(
                    {c, InvocationError::INVALID_RECEIVER, {}, receiver->error});
                continue;
            }
            current.scores.push_back(receiver->score);
        }
        bool valid = true;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& value = i < arguments.size()
                                    ? arguments[i]
                                    : candidate.trailing_defaults[i - (count - defaults)];
            const auto match = candidate.function.assessArgument(i, value, policy);
            if (!match) {
                result.rejected.push_back(
                    {c, InvocationError::ARGUMENT_CONVERSION, i, match.error});
                valid = false;
                break;
            }
            if (i < arguments.size())
                current.scores.push_back(match.score);
        }
        if (valid)
            viable.push_back(std::move(current));
    }
    for (const auto& candidate : viable) {
        bool dominated = false;
        for (const auto& other : viable) {
            if (overload_detail::dominates(other, candidate)) {
                dominated = true;
                break;
            }
        }
        if (!dominated)
            result.best_candidates.push_back(candidate.index);
    }
    if (result.best_candidates.empty())
        result.error = InvocationError::NO_VIABLE_OVERLOAD;
    else if (result.best_candidates.size() != 1)
        result.error = InvocationError::AMBIGUOUS_OVERLOAD;
    return result;
}

} // namespace overload_detail

[[nodiscard]] inline COverloadResolution
resolve_overload(std::span<const COverloadCandidate> candidates,
                 std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                 std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource,
        [](const COverloadCandidate&) -> std::optional<CArgumentMatch> { return {}; });
}

struct COverloadCallResult {
    COverloadResolution resolution;
    CInvocationResult invocation;
    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(invocation);
    }
};

/// Resolve once and execute only the unique winner. A native call failure does
/// not cause a retry with another overload. Default values are copied only for
/// the selected candidate, using the supplied resource for string storage.
namespace overload_detail {
[[nodiscard]] inline COverloadCallResult
invoke_overload_impl(CObjectRegistry* objects, std::span<const COverloadCandidate> candidates,
                     std::span<const BoundaryValue> arguments, CConversionPolicy policy,
                     std::pmr::memory_resource* resource) {
    auto resolution = resolve_overload(candidates, arguments, policy, resource);
    if (!resolution) {
        const auto error = resolution.error;
        return {std::move(resolution), {{}, error, {}, ConversionError::NONE}};
    }
    const auto& candidate = candidates[*resolution.selected()];
    const auto count = candidate.function.signature().parameters.size();
    if (count == arguments.size())
        return {std::move(resolution),
                objects ? candidate.function.invoke(*objects, arguments, policy, resource)
                        : candidate.function.invoke(arguments, policy, resource)};
    std::pmr::vector<BoundaryValue> complete(resource);
    complete.reserve(count);
    for (const auto& value : arguments)
        complete.push_back(overload_detail::copy_value(value, resource));
    for (auto i = arguments.size(); i < count; ++i)
        complete.push_back(overload_detail::copy_value(
            candidate.trailing_defaults[i - (count - candidate.trailing_defaults.size())],
            resource));
    return {std::move(resolution),
            objects ? candidate.function.invoke(*objects, complete, policy, resource)
                    : candidate.function.invoke(complete, policy, resource)};
}

} // namespace overload_detail

[[nodiscard]] inline COverloadCallResult
invoke_overload(std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(nullptr, candidates, arguments, policy, resource);
}
[[nodiscard]] inline COverloadCallResult
invoke_overload(CObjectRegistry& objects, std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(&objects, candidates, arguments, policy, resource);
}

/// Explicit native typing performs a real checked conversion first, then
/// preserves the exact native type preference of the resulting numeric value.
template <class T>
[[nodiscard]] CConversionResult<BoundaryValue>
cast_native(const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    const auto converted = convert<T>(value, policy);
    if (!converted)
        return conversion_detail::failure<BoundaryValue>(converted.error);
    return {function_detail::to_boundary<T>(*converted.value, resource), converted.rank,
            ConversionError::NONE};
}

namespace overload_detail {
template <class... T>
CConversionResult<BoundaryValue> cast_direct_type(CTypeId target, const BoundaryValue& value,
                                                 CConversionPolicy policy,
                                                 std::pmr::memory_resource* resource) {
    auto result = conversion_detail::failure<BoundaryValue>(ConversionError::INCOMPATIBLE);
    // The identity of a type is not an instruction to construct arbitrary storage.
    // Only the supported direct boundary types participate in this operation.
    (void)((target == type_id<T>() ? (result = cast_native<T>(value, policy, resource), true)
                                   : false) ||
           ...);
    return result;
}
} // namespace overload_detail

/// Runtime counterpart of cast_native<T>, e.g. after resolving a textual name
/// through TypeNames. Unsupported native types return incompatible.
[[nodiscard]] inline CConversionResult<BoundaryValue>
cast_native(CTypeId target, const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* resource = std::pmr::get_default_resource()) {
    return overload_detail::cast_direct_type<
        bool, char, signed char, unsigned char, wchar_t, char8_t, char16_t, char32_t, short,
        unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long,
        float, double, long double, std::string_view, std::nullptr_t>(target, value, policy,
                                                                      resource);
}

} // namespace ilcpl
