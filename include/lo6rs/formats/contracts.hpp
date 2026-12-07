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
class CFallbackValue;
} // namespace lo6rs
namespace lo6rs::serialization {
class CObjectGraph;
namespace detail {
class CUnknownPopulationBuilder;
}
/// Invalid representation, malformed data, or violated serialization contract.
struct CError : std::runtime_error {
    using std::runtime_error::runtime_error;
};
enum class UnknownFieldPolicy { REJECT, IGNORE, PRESERVE, DELEGATE };
enum class UnknownClassPolicy { REJECT, PRESERVE };
// Explicitly select the identity representation independently of resource names.
enum class ObjectIdentityEncoding { SEQUENTIAL, ADDRESS32, FORMAT_DEFINED };
} // namespace lo6rs::serialization
