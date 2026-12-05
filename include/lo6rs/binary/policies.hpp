/** @file
 * @brief Binary representation and schema-selection policies.
 */
#pragma once

namespace lo6rs::serialization {
// Physical section order is independent of discovery order and dependencies.
enum class BinarySection { STRINGS, CLASSES, OBJECTS };
enum class StringRepresentation { LENGTH32, LENGTH_VARUINT, TERMINATED, DICTIONARY };
enum class BinaryIndexEncoding { FIXED32, VARUINT };
enum class BinaryOffsetEncoding { FIXED32, FIXED64 };
enum class BinaryReferenceEncoding { LEGACY_STRING, NUMERIC };
enum class BinarySchemaSource { EXTERNAL, VERSIONED_EXTERNAL, EMBEDDED };
enum class BinaryFieldFraming { POSITIONAL, LENGTH_PREFIXED };
enum class BinarySchemaEvolution { EXACT, COMPATIBLE };

} // namespace lo6rs::serialization
