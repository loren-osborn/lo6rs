# C++ naming migration

This guide records the staged C++ API changes. It is not a guarantee that every identifier is migrated. Explicit wire, reflection and scripting strings must remain unchanged. Generated API references require regeneration with the pinned tools. See the [shared policy](coding-style.md) and [ILCPL mappings](../../ILCPL/docs/naming-migration.md).

## Library-owned type mappings

| Previous | Current |
| --- | --- |
| `AddressIdentity32` | `CAddressIdentity32` |
| `ArgumentHolder` | `CArgumentHolder` |
| `Asciibetical` | `CAsciibetical` |
| `AssociativeCodec` | `CAssociativeCodec` |
| `BinaryClassLayout` | `CBinaryClassLayout` |
| `BinaryConfiguration` | `CBinaryConfiguration` |
| `BinaryDocumentInfo` | `CBinaryDocumentInfo` |
| `BinaryDocumentSession` | `CBinaryDocumentSession` |
| `BinaryPropertyLayout` | `CBinaryPropertyLayout` |
| `BinaryTypeLayout` | `CBinaryTypeLayout` |
| `BitfieldField` | `CBitfieldField` |
| `BitfieldInteger` | `CBitfieldInteger` |
| `BitfieldMember` | `CBitfieldMember` |
| `BoundField` | `CBoundField` |
| `ByteBuffer` | `CByteBuffer` |
| `ClassDeclarations` | `CClassDeclarations` |
| `ClassDictionary` | `CClassDictionary` |
| `ClassListTag` | `CClassListTag` |
| `ClassRecord` | `CClassRecord` |
| `CommandModel` | `CCommandModel` |
| `CommandResult` | `CCommandResult` |
| `CompiledBinaryFormat` | `CCompiledBinaryFormat` |
| `CompiledDocumentFormat` | `CCompiledDocumentFormat` |
| `CompiledStreamFormat` | `CCompiledStreamFormat` |
| `CompiledStreamValues` | `CCompiledStreamValues` |
| `DecimalEvidence` | `CDecimalEvidence` |
| `DocumentConfiguration` | `CDocumentConfiguration` |
| `DocumentTransport` | `CDocumentTransport` |
| `DuktapeEngine` | `CDuktapeEngine` |
| `DynamicProperty` | `CDynamicProperty` |
| `DynamicPropertyBag` | `CDynamicPropertyBag` |
| `DynamicPropertySchema` | `CDynamicPropertySchema` |
| `DynamicPropertyType` | `CDynamicPropertyType` |
| `DynamicStructure` | `CDynamicStructure` |
| `EditorRegistry` | `CEditorRegistry` |
| `EnumLabel` | `CEnumLabel` |
| `ExtractionCatalog` | `CExtractionCatalog` |
| `FieldHeader` | `CFieldHeader` |
| `FieldLayout` | `CFieldLayout` |
| `GeneratedBridgeLayers` | `CGeneratedBridgeLayers` |
| `GeneratedMethodContract` | `CGeneratedMethodContract` |
| `GeneratedSignature` | `CGeneratedSignature` |
| `GenericData` | `CGenericData` |
| `GenericParser` | `CGenericParser` |
| `GenericProperty` | `CGenericProperty` |
| `GenericStructure` | `CGenericStructure` |
| `GenericValue` | `CGenericValue` |
| `GraphNode` | `CGraphNode` |
| `GraphOperationPlan` | `CGraphOperationPlan` |
| `GraphReadSession` | `CGraphReadSession` |
| `InlineGraphFraming` | `CInlineGraphFraming` |
| `InlineGraphRecord` | `CInlineGraphRecord` |
| `InlineGraphReference` | `CInlineGraphReference` |
| `IsAssociativeContainer` | `CIsAssociativeContainer` |
| `IsStructuredCollection` | `CIsStructuredCollection` |
| `IsVector` | `CIsVector` |
| `LanguagePack` | `CLanguagePack` |
| `LegacyText` | `CLegacyText` |
| `ListIndex` | `CListIndex` |
| `ListSource` | `CListSource` |
| `ListToken` | `CListToken` |
| `LoadingFlag` | `CLoadingFlag` |
| `LoadingScope` | `CLoadingScope` |
| `LocalizedString` | `CLocalizedString` |
| `LuaEngine` | `CLuaEngine` |
| `MasterResourceList` | `CMasterResourceList` |
| `MergeGraphScanner` | `CMergeGraphScanner` |
| `MetadataDefinition` | `CMetadataDefinition` |
| `MetadataSchema` | `CMetadataSchema` |
| `MetadataValue` | `CMetadataValue` |
| `MethodRecord` | `CMethodRecord` |
| `MutationScope` | `CMutationScope` |
| `NameDirectory` | `CNameDirectory` |
| `NamedFieldLayoutCodec` | `CNamedFieldLayoutCodec` |
| `NamedParameter` | `CNamedParameter` |
| `NativeType` | `CNativeType` |
| `NodeEngine` | `CNodeEngine` |
| `NumericBounds` | `CNumericBounds` |
| `ObjectBindings` | `CObjectBindings` |
| `ObjectGraph` | `CObjectGraph` |
| `ObjectLayout` | `CObjectLayout` |
| `ObjectReadEdge` | `CObjectReadEdge` |
| `ObjectRef` | `CObjectRef` |
| `ObjectToken` | `CObjectToken` |
| `ObjectView` | `CObjectView` |
| `ObjectWriteEdge` | `CObjectWriteEdge` |
| `ObjectWriteTraversal` | `CObjectWriteTraversal` |
| `OpaqueStreamProvenance` | `COpaqueStreamProvenance` |
| `ParsedSections` | `CParsedSections` |
| `Point2` | `CPoint2` |
| `PropertyRecord` | `CPropertyRecord` |
| `PropertySnapshot` | `CPropertySnapshot` |
| `PurgeScope` | `CPurgeScope` |
| `PurgingScope` | `CPurgingScope` |
| `ReflectedPropertyView` | `CReflectedPropertyView` |
| `ResourceBorrow` | `CResourceBorrow` |
| `ResourceIndex` | `CResourceIndex` |
| `ResourceOrigin` | `CResourceOrigin` |
| `Rgba8` | `CRgba8` |
| `RuntimePropertyAccess` | `CRuntimePropertyAccess` |
| `RuntimeValue` | `CRuntimeValue` |
| `SafeCopyAssignment` | `CSafeCopyAssignment` |
| `SectionLayout` | `CSectionLayout` |
| `SequenceReader` | `CSequenceReader` |
| `SerializationFieldContext` | `CSerializationFieldContext` |
| `SerializedMetadata` | `CSerializedMetadata` |
| `SetResourceResult` | `CSetResourceResult` |
| `StaticEnumLabels` | `CStaticEnumLabels` |
| `StreamBackend` | `CStreamBackend` |
| `StreamBinaryHeader` | `CStreamBinaryHeader` |
| `StreamBinaryHeaderCodec` | `CStreamBinaryHeaderCodec` |
| `StreamBoundary` | `CStreamBoundary` |
| `StreamCollectionAccess` | `CStreamCollectionAccess` |
| `StreamCollectionCodec` | `CStreamCollectionCodec` |
| `StreamConfiguration` | `CStreamConfiguration` |
| `StreamDictionary` | `CStreamDictionary` |
| `StreamFieldCodec` | `CStreamFieldCodec` |
| `StreamGraphEnvelopeAccess` | `CStreamGraphEnvelopeAccess` |
| `StreamGraphEnvelopeCodec` | `CStreamGraphEnvelopeCodec` |
| `StreamIndexCodec` | `CStreamIndexCodec` |
| `StreamIntegerCodec` | `CStreamIntegerCodec` |
| `StreamIntegerShape` | `CStreamIntegerShape` |
| `StreamSectionComponent` | `CStreamSectionComponent` |
| `StreamSectionPlan` | `CStreamSectionPlan` |
| `StreamSectionSpec` | `CStreamSectionSpec` |
| `StreamSectionState` | `CStreamSectionState` |
| `StreamSectionStates` | `CStreamSectionStates` |
| `StreamStringCodec` | `CStreamStringCodec` |
| `StreamStringPool` | `CStreamStringPool` |
| `StreamStringServices` | `CStreamStringServices` |
| `StreamValueAccess` | `CStreamValueAccess` |
| `StreamValueConfiguration` | `CStreamValueConfiguration` |
| `StringHash` | `CStringHash` |
| `SuppressExtraction` | `CSuppressExtraction` |
| `TextSyntax` | `CTextSyntax` |
| `TranslationEntry` | `CTranslationEntry` |
| `TreeDiscovery` | `CTreeDiscovery` |
| `TreeReadSession` | `CTreeReadSession` |
| `UniqueTags` | `CUniqueTags` |
| `UnknownPopulationBuilder` | `CUnknownPopulationBuilder` |
| `ValueConversions` | `CValueConversions` |
| `VirtualFilesystem` | `CVirtualFilesystem` |

## Built-in scoped enumerators

The C++ enumerators below are now uppercase. Explicit serialized and scripting names, and existing `RuntimeOverride` macro policy tokens, are unchanged.

| Enum type | Renamed enumerators |
| --- | --- |
| `BinaryFieldFraming` | `length_prefixed` → `LENGTH_PREFIXED`, `positional` → `POSITIONAL` |
| `BinaryIndexEncoding` | `fixed32` → `FIXED32`, `varuint` → `VARUINT` |
| `BinaryIntegerEncoding` | `fixed_little_endian` → `FIXED_LITTLE_ENDIAN`, `zigzag_varuint` → `ZIGZAG_VARUINT` |
| `BinaryOffsetEncoding` | `fixed32` → `FIXED32`, `fixed64` → `FIXED64` |
| `BinaryReferenceEncoding` | `legacy_string` → `LEGACY_STRING`, `numeric` → `NUMERIC` |
| `BinarySchemaEvolution` | `compatible` → `COMPATIBLE`, `exact` → `EXACT` |
| `BinarySchemaSource` | `embedded` → `EMBEDDED`, `external` → `EXTERNAL`, `versioned_external` → `VERSIONED_EXTERNAL` |
| `BinarySection` | `classes` → `CLASSES`, `objects` → `OBJECTS`, `strings` → `STRINGS` |
| `DocumentMode` | `direct_object` → `DIRECT_OBJECT`, `forest` → `FOREST`, `graph` → `GRAPH`, `tree` → `TREE` |
| `EmbeddedEncounter` | `allow_repeat` → `ALLOW_REPEAT`, `reject_repeat` → `REJECT_REPEAT` |
| `EvidenceSpelling` | `exact_numeric` → `EXACT_NUMERIC`, `ordinary` → `ORDINARY` |
| `GraphEnvelope` | `component_records` → `COMPONENT_RECORDS`, `component_streamed` → `COMPONENT_STREAMED`, `format_records` → `FORMAT_RECORDS`, `inline_definitions` → `INLINE_DEFINITIONS`, `positional_table` → `POSITIONAL_TABLE` |
| `HistoryRetention` | `discard` → `DISCARD`, `retain` → `RETAIN` |
| `IndexMode` | `decimal` → `DECIMAL`, `fixed32` → `FIXED32`, `network32` → `NETWORK32`, `variable` → `VARIABLE` |
| `MetadataTarget` | `both` → `BOTH`, `class_definition` → `CLASS_DEFINITION`, `property` → `PROPERTY` |
| `NativeBridgeContract` | `automatic` → `AUTOMATIC`, `custom` → `CUSTOM`, `disabled` → `DISABLED` |
| `ObjectEdgeKind` | `borrowed` → `BORROWED`, `embedded` → `EMBEDDED`, `shared` → `SHARED`, `weak` → `WEAK` |
| `ObjectIdentityEncoding` | `address32` → `ADDRESS32`, `format_defined` → `FORMAT_DEFINED`, `sequential` → `SEQUENTIAL` |
| `ObjectReferenceKind` | `borrowed` → `BORROWED`, `none` → `NONE`, `shared` → `SHARED`, `weak` → `WEAK` |
| `Passing` | `const_reference` → `CONST_REFERENCE`, `mutable_reference` → `MUTABLE_REFERENCE`, `value` → `VALUE` |
| `PixelFormat` | `indexed8` → `INDEXED8`, `rgb565_le` → `RGB565_LE`, `rgb8` → `RGB8`, `rgba8` → `RGBA8` |
| `PropertyPresentation` | `hidden` → `HIDDEN`, `non_editable` → `NON_EDITABLE`, `normal` → `NORMAL` |
| `RecoveredMetadataStatus` | `duplicate_key` → `DUPLICATE_KEY`, `invalid_value` → `INVALID_VALUE`, `unknown_key` → `UNKNOWN_KEY`, `unsupported_encoding` → `UNSUPPORTED_ENCODING`, `valid` → `VALID` |
| `RecoveryDocumentKind` | `direct_object` → `DIRECT_OBJECT`, `graph` → `GRAPH`, `tree` → `TREE` |
| `RuntimeOverride` | `fallback_allowed` → `FALLBACK_ALLOWED`, `required` → `REQUIRED` |
| `SameList` | `cyclic` → `CYCLIC`, `prohibited` → `PROHIBITED` |
| `SchemaReadMode` | `inspect_only` → `INSPECT_ONLY`, `reconcile_native` → `RECONCILE_NATIVE` |
| `StreamBoundaryContext` | `consecutive_values` → `CONSECUTIVE_VALUES`, `grammar_separated` → `GRAMMAR_SEPARATED`, `payload_frame` → `PAYLOAD_FRAME` |
| `StreamBoundaryKind` | `byte_length_prefix` → `BYTE_LENGTH_PREFIX`, `delegated` → `DELEGATED`, `element_count` → `ELEMENT_COUNT`, `enclosure` → `ENCLOSURE`, `fixed_bytes` → `FIXED_BYTES`, `grammar_separator` → `GRAMMAR_SEPARATOR`, `intrinsic` → `INTRINSIC`, `remaining_extent` → `REMAINING_EXTENT`, `schema_extent` → `SCHEMA_EXTENT`, `terminator` → `TERMINATOR` |
| `StreamDirection` | `read` → `READ`, `write` → `WRITE` |
| `StreamDocumentKind` | `binary` → `BINARY`, `text` → `TEXT` |
| `StreamFieldSkipping` | `supported` → `SUPPORTED`, `unsupported` → `UNSUPPORTED` |
| `StreamGrammar` | `text` → `TEXT`, `wire` → `WIRE` |
| `StreamGraphBodyMode` | `staged` → `STAGED`, `streamed` → `STREAMED` |
| `StreamOpaquePolicy` | `preserve_compatible` → `PRESERVE_COMPATIBLE`, `reject` → `REJECT` |
| `StreamPoolAvailability` | `absent` → `ABSENT`, `available` → `AVAILABLE` |
| `StreamPoolRequirement` | `none` → `NONE`, `string_pool` → `STRING_POOL` |
| `StreamRepresentation` | `binary_only` → `BINARY_ONLY`, `text_compatible` → `TEXT_COMPATIBLE` |
| `StreamSignedness` | `signed_value` → `SIGNED_VALUE`, `unsigned_value` → `UNSIGNED_VALUE` |
| `StreamStringRole` | `class_name` → `CLASS_NAME`, `enum_name` → `ENUM_NAME`, `resource_name` → `RESOURCE_NAME`, `schema` → `SCHEMA`, `value` → `VALUE` |
| `StreamTokenBoundary` | `grammar_separator` → `GRAMMAR_SEPARATOR`, `self_delimiting` → `SELF_DELIMITING` |
| `StringRepresentation` | `dictionary` → `DICTIONARY`, `length32` → `LENGTH32`, `length_varuint` → `LENGTH_VARUINT`, `terminated` → `TERMINATED` |
| `TextCollectionLayout` | `compact` → `COMPACT`, `indented` → `INDENTED` |
| `TraversalTopology` | `graph` → `GRAPH`, `tree` → `TREE` |
| `TypeKind` | `array` → `ARRAY`, `associative` → `ASSOCIATIVE`, `bitfield` → `BITFIELD`, `blob` → `BLOB`, `enumeration` → `ENUMERATION`, `floating` → `FLOATING`, `image` → `IMAGE`, `integer` → `INTEGER`, `list_item` → `LIST_ITEM`, `object` → `OBJECT`, `optional` → `OPTIONAL`, `pointer` → `POINTER`, `reference` → `REFERENCE`, `sequence` → `SEQUENCE`, `value` → `VALUE`, `void_type` → `VOID_TYPE` |
| `UnknownClassPolicy` | `preserve` → `PRESERVE`, `reject` → `REJECT` |
| `UnknownFieldPolicy` | `delegate` → `DELEGATE`, `ignore` → `IGNORE`, `preserve` → `PRESERVE`, `reject` → `REJECT` |

## Qualification and remaining work

The targeted core GCC regression set passes after both library-type and
enumerator migrations (12 tests). Five additional tests cover generated
bridges, the generated placeholder link, unknown classes, localization and
class publication. A lexical comparison of changed C++ files found no changes
to explicit string literals. This is not a proof of serialization or macro
compatibility; full regression and cross-platform qualification are still
required. Generic nested and macro-generated types, member functions, fields,
constants and pointer names require further review. The pinned formatter,
Doxygen, and qualified mandatory naming checks remain outstanding.
