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
    UNSPECIFIED,
    INTEGER,
    SIGNED_INTEGER,
    UNSIGNED_INTEGER,
    FLOATING_POINT
};

struct CNumericPreference {
    NumericCategory m_category = NumericCategory::UNSPECIFIED;
    std::optional<unsigned> m_widthBits;
    // Explicit native intent, not a guarantee of representability.
    std::optional<CTypeId> m_nativeType;
};

struct CNumber {
    NumericStorage m_storage;
    CNumericPreference m_preference;
};

/// Bindings select a profile and supply a semantic width only when meaningful.
/// A floating transport can represent a language's untyped numeric category.
struct CNumericCapabilities {
    bool m_bDistinguishesIntegerAndFloating = false;
    bool m_bDistinguishesIntegerSignedness = false;
    bool m_bPrefersIntegerWidth = false;
    bool m_bPrefersFloatingWidth = false;

    [[nodiscard]] CNumber describe(NumericStorage storage, NumericCategory source_category,
                                   std::optional<unsigned> source_width_bits = {}) const noexcept {
        CNumericPreference preference;
        if (m_bDistinguishesIntegerAndFloating) {
            if (source_category == NumericCategory::FLOATING_POINT) {
                preference.m_category = source_category;
                if (m_bPrefersFloatingWidth)
                    preference.m_widthBits = source_width_bits;
            } else if (source_category != NumericCategory::UNSPECIFIED) {
                preference.m_category =
                    m_bDistinguishesIntegerSignedness ? source_category : NumericCategory::INTEGER;
                if (m_bPrefersIntegerWidth)
                    preference.m_widthBits = source_width_bits;
            }
        }
        return {storage, preference};
    }
};

struct CNull {};

/// Preserve the enum's actual native integer value, including positioned values.
/// Declared member validation and symbolic conversion belong to B5.
struct CEnumerationValue {
    CTypeId m_type;
    std::variant<std::int64_t, std::uint64_t> m_value;
    // Optional symbolic name from static, application-registered metadata.
    // The name is presentation metadata, never authoritative for conversion.
    std::string_view m_name = {};
};

/// Direct boundary values and retained native object/callable handles. Omitted
/// arguments and undefined remain separate decisions.
using BoundaryValue = std::variant<CNull, bool, CNumber, std::pmr::string, CEnumerationValue,
                                   CObjectHandle, CCallableHandle>;

} // namespace ilcpl
