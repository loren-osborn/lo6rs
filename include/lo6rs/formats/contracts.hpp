/** @file
 * @brief Common serialization names, errors and policy enums.
 */
#pragma once
#include <stdexcept>

namespace lo6rs {
class CClassInfo;
class CListBase;
class CType;
class CProperty;
class CObject;
class CRuntimeValue;
} // namespace lo6rs
namespace lo6rs::serialization {
class CObjectGraph;
namespace detail {
class CUnknownPopulationBuilder;
}
/// Invalid representation, malformed data, or violated serialization contract.
struct Error : std::runtime_error {
    using std::runtime_error::runtime_error;
};
enum class UnknownFieldPolicy { reject, ignore, preserve, delegate };
enum class UnknownClassPolicy { reject, preserve };
// Explicitly select the identity representation independently of resource names.
enum class ObjectIdentityEncoding { sequential, address32, format_defined };
} // namespace lo6rs::serialization
