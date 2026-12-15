/** @file
 * @brief Borrowed result-first string dictionary service.
 */
#pragma once
#include <lo6rs/failure_reporting.hpp>
#include <string_view>

namespace lo6rs::serialization {
struct CContext;
/// A document-local string mapping; the service owner controls view lifetime.
class CStreamStringPool {
public:
    virtual ~CStreamStringPool() = default;
    virtual CResult<std::size_t> internStringImpl(std::string_view, const CContext&,
                                                 CCallStackDebugContext&) = 0;
    virtual CResult<std::string_view> lookupStringImpl(std::size_t,
                                                      CCallStackDebugContext&) const = 0;
    [[nodiscard]] CResult<std::size_t> tryInternString(std::string_view value,
                                                      const CContext& c) {
        CCallStackDebugContext context;
        return internStringImpl(value, c, context);
    }
    [[nodiscard]] CResult<std::string_view> tryLookupString(std::size_t id) const {
        CCallStackDebugContext context;
        return lookupStringImpl(id, context);
    }
#if LO6RS_HAS_EXCEPTIONS
    // Temporary adapters for the old virtual string-codec callers.
    std::size_t internString(std::string_view value, const CContext& c) {
        return detail::legacy_result_value(tryInternString(value, c));
    }
    std::string_view lookupString(std::size_t id) const {
        return detail::legacy_result_value(tryLookupString(id));
    }
#endif
};
} // namespace lo6rs::serialization
