#pragma once

#include <ilcpl/type_identity.hpp>
#include <ilcpl/object_handles.hpp>
#include <ilcpl/callable_handle.hpp>

#include <cstdint>
#include <memory_resource>
#include <optional>
#include <string>
#include <string_view>
#include <variant>

namespace ilcpl {

/// The transport representation is independent of the originating language's
/// semantic numeric category. No integral value is forced through a float.
using NumericStorage = std::variant<std::int64_t, std::uint64_t, long double>;

enum class NumericCategory {
    unspecified,
    integer,
    signed_integer,
    unsigned_integer,
    floating_point
};

struct NumericPreference {
    NumericCategory category = NumericCategory::unspecified;
    std::optional<unsigned> width_bits;
    // Explicit native intent, not a guarantee of representability.
    std::optional<CTypeId> native_type;
};

struct Number {
    NumericStorage storage;
    NumericPreference preference;
};

/// Bindings select a profile and supply a semantic width only when meaningful.
/// A floating transport can represent a language's untyped numeric category.
struct NumericCapabilities {
    bool distinguishes_integer_and_floating = false;
    bool distinguishes_integer_signedness = false;
    bool prefers_integer_width = false;
    bool prefers_floating_width = false;

    [[nodiscard]] Number describe(NumericStorage storage, NumericCategory source_category,
                                  std::optional<unsigned> source_width_bits = {}) const noexcept {
        NumericPreference preference;
        if (distinguishes_integer_and_floating) {
            if (source_category == NumericCategory::floating_point) {
                preference.category = source_category;
                if (prefers_floating_width)
                    preference.width_bits = source_width_bits;
            } else if (source_category != NumericCategory::unspecified) {
                preference.category =
                    distinguishes_integer_signedness ? source_category : NumericCategory::integer;
                if (prefers_integer_width)
                    preference.width_bits = source_width_bits;
            }
        }
        return {storage, preference};
    }
};

struct Null {};

/// Preserve the enum's actual native integer value, including positioned values.
/// Declared member validation and symbolic conversion belong to B5.
struct EnumerationValue {
    CTypeId type;
    std::variant<std::int64_t, std::uint64_t> value;
    // Optional symbolic name from static, application-registered metadata.
    // The name is presentation metadata, never authoritative for conversion.
    std::string_view name = {};
};

/// Direct boundary values and retained native object/callable handles. Omitted
/// arguments and undefined remain separate decisions.
using BoundaryValue = std::variant<Null, bool, Number, std::pmr::string, EnumerationValue,
                                   ObjectHandle, CallableHandle>;

} // namespace ilcpl
