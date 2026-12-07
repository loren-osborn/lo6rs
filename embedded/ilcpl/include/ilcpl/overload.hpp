#pragma once

#include <ilcpl/native_function.hpp>

#include <vector>

namespace ilcpl {

/// A candidate in one exposed overload set. Defaults correspond to the trailing
/// parameters. Their storage must remain alive and unchanged through resolution
/// and invocation. C++ default expressions are not automatically discoverable.
struct COverloadCandidate {
    CFunction m_function;
    std::span<const BoundaryValue> m_trailingDefaults{};
};

struct CCandidateRejection {
    std::size_t m_candidateIndex;
    InvocationError m_error;
    std::optional<std::size_t> m_argumentIndex;
    ConversionError m_conversionError = ConversionError::NONE;
};

struct COverloadResolution {
    std::pmr::vector<std::size_t> m_bestCandidates;
    std::pmr::vector<CCandidateRejection> m_rejected;
    InvocationError m_error = InvocationError::NONE;

    explicit COverloadResolution(std::pmr::memory_resource* resource_ptr)
        : m_bestCandidates(resource_ptr), m_rejected(resource_ptr) {}
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_error == InvocationError::NONE;
    }
    [[nodiscard]] std::optional<std::size_t> selected() const noexcept {
        if (*this && m_bestCandidates.size() == 1)
            return m_bestCandidates.front();
        return {};
    }
};

/// A viable candidate assessed by a language/application adapter. Scores
/// correspond to the same supplied arguments (and optional receiver) in order.
struct CAssessedCandidate {
    std::size_t m_index;
    std::pmr::vector<CArgumentScore> m_scores;
};

namespace overload_detail {
// A better overload is no worse for every supplied argument and strictly
// better for at least one. Defaults are checked, but do not break ties.
inline bool dominates(const CAssessedCandidate& left, const CAssessedCandidate& right) noexcept {
    bool better_bool = false;
    for (std::size_t i = 0; i < left.m_scores.size(); ++i) {
        if (left.m_scores[i] > right.m_scores[i])
            return false;
        better_bool = better_bool || left.m_scores[i] < right.m_scores[i];
    }
    return better_bool;
}

inline BoundaryValue copy_value(const BoundaryValue& value,
                                std::pmr::memory_resource* resource_ptr) {
    if (const auto* text_ptr = std::get_if<std::pmr::string>(&value))
        return std::pmr::string(*text_ptr, resource_ptr);
    return value;
}
} // namespace overload_detail

/// Rank already-assessed candidates using the same Pareto rule as native
/// function and member overloads. Application-specific transports can assess
/// their own values without duplicating the resolution policy. All candidates
/// must have the same score count; an incompatible score rejects that candidate.
[[nodiscard]] inline COverloadResolution rank_assessed_overloads(
    std::span<const CAssessedCandidate> candidates,
    std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    COverloadResolution result(resource_ptr);
    std::pmr::vector<const CAssessedCandidate*> viable(resource_ptr);
    for (const auto& candidate : candidates) {
        if (candidate.m_scores.size() != candidates.front().m_scores.size()) {
            result.m_rejected.push_back({candidate.m_index, InvocationError::WRONG_ARITY, {}});
            continue;
        }
        bool valid_bool = true;
        for (const auto& score : candidate.m_scores)
            if (score.m_rank == ConversionRank::INCOMPATIBLE) {
                valid_bool = false;
                break;
            }
        if (valid_bool)
            viable.push_back(&candidate);
        else
            result.m_rejected.push_back(
                {candidate.m_index, InvocationError::ARGUMENT_CONVERSION, {}});
    }
    for (const auto* candidate_ptr : viable) {
        bool dominated_bool = false;
        for (const auto* other_ptr : viable) {
            if (overload_detail::dominates(*other_ptr, *candidate_ptr)) {
                dominated_bool = true;
                break;
            }
        }
        if (!dominated_bool)
            result.m_bestCandidates.push_back(candidate_ptr->m_index);
    }
    if (result.m_bestCandidates.empty())
        result.m_error = InvocationError::NO_VIABLE_OVERLOAD;
    else if (result.m_bestCandidates.size() != 1)
        result.m_error = InvocationError::AMBIGUOUS_OVERLOAD;
    return result;
}

/// Assess candidates without executing any registered function. The candidate
/// indices refer to the supplied span. A result with multiple undominated
/// candidates is ambiguous, regardless of registration order or return type.
namespace overload_detail {
template <class Candidate, class ReceiverMatch>
[[nodiscard]] COverloadResolution
resolve_candidates(std::span<const Candidate> candidates, std::span<const BoundaryValue> arguments,
                   CConversionPolicy policy, std::pmr::memory_resource* resource_ptr,
                   ReceiverMatch receiver_match) {
    COverloadResolution result(resource_ptr);
    std::pmr::vector<CAssessedCandidate> viable(resource_ptr);
    for (std::size_t c = 0; c < candidates.size(); ++c) {
        const auto& candidate = candidates[c];
        const auto count = candidate.m_function.signature().m_parameters.size();
        const auto defaults = candidate.m_trailingDefaults.size();
        if (defaults > count || arguments.size() > count || arguments.size() < count - defaults) {
            result.m_rejected.push_back({c, InvocationError::WRONG_ARITY, {}});
            continue;
        }
        CAssessedCandidate current{c, std::pmr::vector<CArgumentScore>(resource_ptr)};
        current.m_scores.reserve(arguments.size());
        if (const auto receiver = receiver_match(candidate)) {
            if (!*receiver) {
                result.m_rejected.push_back(
                    {c, InvocationError::INVALID_RECEIVER, {}, receiver->m_error});
                continue;
            }
            current.m_scores.push_back(receiver->m_score);
        }
        bool valid_bool = true;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& value = i < arguments.size()
                                    ? arguments[i]
                                    : candidate.m_trailingDefaults[i - (count - defaults)];
            const auto match = candidate.m_function.assessArgument(i, value, policy);
            if (!match) {
                result.m_rejected.push_back(
                    {c, InvocationError::ARGUMENT_CONVERSION, i, match.m_error});
                valid_bool = false;
                break;
            }
            if (i < arguments.size())
                current.m_scores.push_back(match.m_score);
        }
        if (valid_bool)
            viable.push_back(std::move(current));
    }
    auto ranked = rank_assessed_overloads(viable, resource_ptr);
    result.m_bestCandidates = std::move(ranked.m_bestCandidates);
    result.m_error = ranked.m_error;
    return result;
}

} // namespace overload_detail

[[nodiscard]] inline COverloadResolution
resolve_overload(std::span<const COverloadCandidate> candidates,
                 std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                 std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, resource_ptr,
        [](const COverloadCandidate&) -> std::optional<CArgumentMatch> { return {}; });
}

struct COverloadCallResult {
    COverloadResolution m_resolution;
    CInvocationResult m_invocation;
    [[nodiscard]] explicit operator bool() const noexcept {
        return static_cast<bool>(m_invocation);
    }
};

/// Resolve once and execute only the unique winner. A native call failure does
/// not cause a retry with another overload. Default values are copied only for
/// the selected candidate, using the supplied resource for string storage.
namespace overload_detail {
[[nodiscard]] inline COverloadCallResult
invoke_overload_impl(CObjectRegistry* objects_ptr, std::span<const COverloadCandidate> candidates,
                     std::span<const BoundaryValue> arguments, CConversionPolicy policy,
                     std::pmr::memory_resource* resource_ptr) {
    auto resolution = resolve_overload(candidates, arguments, policy, resource_ptr);
    if (!resolution) {
        const auto error = resolution.m_error;
        return {std::move(resolution), {{}, error, {}, ConversionError::NONE}};
    }
    const auto& candidate = candidates[*resolution.selected()];
    const auto count = candidate.m_function.signature().m_parameters.size();
    if (count == arguments.size())
        return {std::move(resolution),
                objects_ptr
                    ? candidate.m_function.invoke(*objects_ptr, arguments, policy, resource_ptr)
                    : candidate.m_function.invoke(arguments, policy, resource_ptr)};
    std::pmr::vector<BoundaryValue> complete(resource_ptr);
    complete.reserve(count);
    for (const auto& value : arguments)
        complete.push_back(overload_detail::copy_value(value, resource_ptr));
    for (auto i = arguments.size(); i < count; ++i)
        complete.push_back(overload_detail::copy_value(
            candidate.m_trailingDefaults[i - (count - candidate.m_trailingDefaults.size())],
            resource_ptr));
    return {std::move(resolution),
            objects_ptr ? candidate.m_function.invoke(*objects_ptr, complete, policy, resource_ptr)
                        : candidate.m_function.invoke(complete, policy, resource_ptr)};
}

} // namespace overload_detail

[[nodiscard]] inline COverloadCallResult
invoke_overload(std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(nullptr, candidates, arguments, policy,
                                                 resource_ptr);
}
[[nodiscard]] inline COverloadCallResult
invoke_overload(CObjectRegistry& objects, std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(&objects, candidates, arguments, policy,
                                                 resource_ptr);
}

/// Explicit native typing performs a real checked conversion first, then
/// preserves the exact native type preference of the resulting numeric value.
template <class T>
[[nodiscard]] CConversionResult<BoundaryValue>
cast_native(const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    const auto converted = convert<T>(value, policy);
    if (!converted)
        return conversion_detail::failure<BoundaryValue>(converted.m_error);
    return {function_detail::to_boundary<T>(*converted.m_value, resource_ptr), converted.m_rank,
            ConversionError::NONE};
}

namespace overload_detail {
template <class... T>
CConversionResult<BoundaryValue> cast_direct_type(CTypeId target, const BoundaryValue& value,
                                                  CConversionPolicy policy,
                                                  std::pmr::memory_resource* resource_ptr) {
    auto result = conversion_detail::failure<BoundaryValue>(ConversionError::INCOMPATIBLE);
    // The identity of a type is not an instruction to construct arbitrary storage.
    // Only the supported direct boundary types participate in this operation.
    (void)((target == type_id<T>() ? (result = cast_native<T>(value, policy, resource_ptr), true)
                                   : false) ||
           ...);
    return result;
}
} // namespace overload_detail

/// Runtime counterpart of cast_native<T>, e.g. after resolving a textual name
/// through TypeNames. Unsupported native types return incompatible.
[[nodiscard]] inline CConversionResult<BoundaryValue>
cast_native(CTypeId target, const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* resource_ptr = std::pmr::get_default_resource()) {
    return overload_detail::cast_direct_type<
        bool, char, signed char, unsigned char, wchar_t, char8_t, char16_t, char32_t, short,
        unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long,
        float, double, long double, std::string_view, std::nullptr_t>(target, value, policy,
                                                                      resource_ptr);
}

} // namespace ilcpl
