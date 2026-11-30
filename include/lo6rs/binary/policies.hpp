/** @file
 * @brief Binary representation and schema-selection policies.
 */
#pragma once

namespace lo6rs::serialization {
// Physical section order is independent of discovery order and dependencies.
enum class BinarySection { strings, classes, objects };
enum class StringRepresentation { length32, length_varuint, terminated, dictionary };
enum class BinaryIndexEncoding { fixed32, varuint };
enum class BinaryOffsetEncoding { fixed32, fixed64 };
enum class BinaryReferenceEncoding { legacy_string, numeric };
enum class BinarySchemaSource { external, versioned_external, embedded };
enum class BinaryFieldFraming { positional, length_prefixed };
enum class BinarySchemaEvolution { exact, compatible };

} // namespace lo6rs::serialization
