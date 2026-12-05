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

    explicit COverloadResolution(std::pmr::memory_resource* pResource)
        : m_bestCandidates(pResource), m_rejected(pResource) {}
    [[nodiscard]] explicit operator bool() const noexcept {
        return m_error == InvocationError::NONE;
    }
    [[nodiscard]] std::optional<std::size_t> selected() const noexcept {
        if (*this && m_bestCandidates.size() == 1)
            return m_bestCandidates.front();
        return {};
    }
};

namespace overload_detail {
struct CViableCandidate {
    std::size_t m_index;
    std::pmr::vector<CArgumentScore> m_scores;
};

// A better overload is no worse for every supplied argument and strictly
// better for at least one. Defaults are checked, but do not break ties.
inline bool dominates(const CViableCandidate& left, const CViableCandidate& right) noexcept {
    bool better = false;
    for (std::size_t i = 0; i < left.m_scores.size(); ++i) {
        if (left.m_scores[i] > right.m_scores[i])
            return false;
        better = better || left.m_scores[i] < right.m_scores[i];
    }
    return better;
}

inline BoundaryValue copy_value(const BoundaryValue& value, std::pmr::memory_resource* pResource) {
    if (const auto* pText = std::get_if<std::pmr::string>(&value))
        return std::pmr::string(*pText, pResource);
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
                   CConversionPolicy policy, std::pmr::memory_resource* pResource,
                   ReceiverMatch receiver_match) {
    COverloadResolution result(pResource);
    std::pmr::vector<overload_detail::CViableCandidate> viable(pResource);
    for (std::size_t c = 0; c < candidates.size(); ++c) {
        const auto& candidate = candidates[c];
        const auto count = candidate.m_function.signature().m_parameters.size();
        const auto defaults = candidate.m_trailingDefaults.size();
        if (defaults > count || arguments.size() > count || arguments.size() < count - defaults) {
            result.m_rejected.push_back({c, InvocationError::WRONG_ARITY, {}});
            continue;
        }
        overload_detail::CViableCandidate current{c, std::pmr::vector<CArgumentScore>(pResource)};
        current.m_scores.reserve(arguments.size());
        if (const auto receiver = receiver_match(candidate)) {
            if (!*receiver) {
                result.m_rejected.push_back(
                    {c, InvocationError::INVALID_RECEIVER, {}, receiver->m_error});
                continue;
            }
            current.m_scores.push_back(receiver->m_score);
        }
        bool valid = true;
        for (std::size_t i = 0; i < count; ++i) {
            const auto& value = i < arguments.size()
                                    ? arguments[i]
                                    : candidate.m_trailingDefaults[i - (count - defaults)];
            const auto match = candidate.m_function.assessArgument(i, value, policy);
            if (!match) {
                result.m_rejected.push_back(
                    {c, InvocationError::ARGUMENT_CONVERSION, i, match.m_error});
                valid = false;
                break;
            }
            if (i < arguments.size())
                current.m_scores.push_back(match.m_score);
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
            result.m_bestCandidates.push_back(candidate.m_index);
    }
    if (result.m_bestCandidates.empty())
        result.m_error = InvocationError::NO_VIABLE_OVERLOAD;
    else if (result.m_bestCandidates.size() != 1)
        result.m_error = InvocationError::AMBIGUOUS_OVERLOAD;
    return result;
}

} // namespace overload_detail

[[nodiscard]] inline COverloadResolution
resolve_overload(std::span<const COverloadCandidate> candidates,
                 std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                 std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) {
    return overload_detail::resolve_candidates(
        candidates, arguments, policy, pResource,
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
invoke_overload_impl(CObjectRegistry* pObjects, std::span<const COverloadCandidate> candidates,
                     std::span<const BoundaryValue> arguments, CConversionPolicy policy,
                     std::pmr::memory_resource* pResource) {
    auto resolution = resolve_overload(candidates, arguments, policy, pResource);
    if (!resolution) {
        const auto error = resolution.m_error;
        return {std::move(resolution), {{}, error, {}, ConversionError::NONE}};
    }
    const auto& candidate = candidates[*resolution.selected()];
    const auto count = candidate.m_function.signature().m_parameters.size();
    if (count == arguments.size())
        return {std::move(resolution),
                pObjects ? candidate.m_function.invoke(*pObjects, arguments, policy, pResource)
                        : candidate.m_function.invoke(arguments, policy, pResource)};
    std::pmr::vector<BoundaryValue> complete(pResource);
    complete.reserve(count);
    for (const auto& value : arguments)
        complete.push_back(overload_detail::copy_value(value, pResource));
    for (auto i = arguments.size(); i < count; ++i)
        complete.push_back(overload_detail::copy_value(
            candidate.m_trailingDefaults[i - (count - candidate.m_trailingDefaults.size())],
            pResource));
    return {std::move(resolution),
            pObjects ? candidate.m_function.invoke(*pObjects, complete, policy, pResource)
                    : candidate.m_function.invoke(complete, policy, pResource)};
}

} // namespace overload_detail

[[nodiscard]] inline COverloadCallResult
invoke_overload(std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(nullptr, candidates, arguments, policy, pResource);
}
[[nodiscard]] inline COverloadCallResult
invoke_overload(CObjectRegistry& objects, std::span<const COverloadCandidate> candidates,
                std::span<const BoundaryValue> arguments, CConversionPolicy policy = {},
                std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) {
    return overload_detail::invoke_overload_impl(&objects, candidates, arguments, policy, pResource);
}

/// Explicit native typing performs a real checked conversion first, then
/// preserves the exact native type preference of the resulting numeric value.
template <class T>
[[nodiscard]] CConversionResult<BoundaryValue>
cast_native(const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) {
    const auto converted = convert<T>(value, policy);
    if (!converted)
        return conversion_detail::failure<BoundaryValue>(converted.m_error);
    return {function_detail::to_boundary<T>(*converted.m_value, pResource), converted.m_rank,
            ConversionError::NONE};
}

namespace overload_detail {
template <class... T>
CConversionResult<BoundaryValue> cast_direct_type(CTypeId target, const BoundaryValue& value,
                                                 CConversionPolicy policy,
                                                 std::pmr::memory_resource* pResource) {
    auto result = conversion_detail::failure<BoundaryValue>(ConversionError::INCOMPATIBLE);
    // The identity of a type is not an instruction to construct arbitrary storage.
    // Only the supported direct boundary types participate in this operation.
    (void)((target == type_id<T>() ? (result = cast_native<T>(value, policy, pResource), true)
                                   : false) ||
           ...);
    return result;
}
} // namespace overload_detail

/// Runtime counterpart of cast_native<T>, e.g. after resolving a textual name
/// through TypeNames. Unsupported native types return incompatible.
[[nodiscard]] inline CConversionResult<BoundaryValue>
cast_native(CTypeId target, const BoundaryValue& value, CConversionPolicy policy = {},
            std::pmr::memory_resource* pResource = std::pmr::get_default_resource()) {
    return overload_detail::cast_direct_type<
        bool, char, signed char, unsigned char, wchar_t, char8_t, char16_t, char32_t, short,
        unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long,
        float, double, long double, std::string_view, std::nullptr_t>(target, value, policy,
                                                                      pResource);
}

} // namespace ilcpl
