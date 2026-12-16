/** @file
 * @brief Document-local identity allocation and lookup, independent of object construction.
 */
#pragma once
#include <lo6rs/formats/identity.hpp>
#include <lo6rs/memory.hpp>

namespace lo6rs::serialization::detail {
// Session-local opaque tokens: fold address bits, then linearly probe on
// collision. Zero is reserved for null, including after unsigned wraparound.
class CAddressIdentity32 {
    memory::UnorderedSet<std::uint32_t> m_used;

public:
    [[nodiscard]] CResult<std::monostate> reserveImpl(std::uint32_t id,
                                                      CCallStackDebugContext& ctx) {
        CCallStackDebugContext::CFrame frame(ctx, {"reserve graph identity"});
        if (!id || !m_used.insert(id).second)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                   "duplicate or zero graph identity"));
        return std::monostate{};
    }
    [[nodiscard]] CResult<std::monostate> reserveSpellingImpl(std::string_view id,
                                                              CCallStackDebugContext& ctx) {
        auto parsed = parse_address_identity_impl(id, ctx);
        if (parsed.encounteredError())
            return CResult<std::monostate>::propagateFailure(parsed);
        return reserveImpl(parsed.value(), ctx);
    }
    [[nodiscard]] CResult<std::uint32_t> assignImpl(std::uint64_t address,
                                                    CCallStackDebugContext& ctx) {
        if (m_used.size() >= UINT32_MAX)
            LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY,
                                   "32-bit object identity space exhausted"));
        auto id = static_cast<std::uint32_t>(address) ^ static_cast<std::uint32_t>(address >> 32);
        if (!id)
            id = 1;
        while (!m_used.insert(id).second)
            if (++id == 0)
                id = 1;
        return id;
    }
#if LO6RS_HAS_EXCEPTIONS
    // Transitional graph writer entry points share the checked implementation.
    /// @exceptionsonly
    void reserve(std::uint32_t id) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(reserveImpl(id, ctx));
    }
    /// @exceptionsonly
    void reserveSpelling(std::string_view id) {
        CCallStackDebugContext ctx;
        (void)legacy_result_value(reserveSpellingImpl(id, ctx));
    }
    /// @exceptionsonly
    std::uint32_t assign(std::uint64_t address) {
        CCallStackDebugContext ctx;
        return legacy_result_value(assignImpl(address, ctx));
    }
#endif
};
using GraphIndices = memory::UnorderedMap<std::string, std::size_t>;
[[nodiscard]] inline CResult<std::size_t>
graph_index_impl(std::string_view id, const GraphIndices& indices, CCallStackDebugContext& ctx) {
    CCallStackDebugContext::CFrame frame(ctx, {"resolve graph identity"});
    auto i = indices.find(std::string(id));
    if (i == indices.end())
        LO6RS_FAIL(ctx, CError(ErrorCode::INVALID_OBJECT_IDENTITY, "invalid graph identity"));
    return i->second;
}
#if LO6RS_HAS_EXCEPTIONS
/// @exceptionsonly
inline std::size_t graph_index(std::string_view id, const GraphIndices& indices) {
    CCallStackDebugContext ctx;
    return legacy_result_value(graph_index_impl(id, indices, ctx));
}
#endif
} // namespace lo6rs::serialization::detail
