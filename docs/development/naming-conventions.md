# C++ naming conventions and compatibility mappings

The [shared coding standard](coding-style.md) is normative; see also the [ILCPL conventions](../../embedded/ilcpl/docs/naming-conventions.md).
Use C-prefixed class, struct and union names, PascalCase scoped enum types,
UPPER_SNAKE_CASE enumerators and named constants, lowerCamelCase methods,
and lower_snake_case free functions, ordinary locals and parameters.
Pointer, Boolean and string designations are discretionary semantic aids:
use `_ptr`, `_bool`, `_str` (or `_cstr` for a genuine C string) for locals
and parameters, or `p`, `b`, `s` after required scope prefixes. Omit redundant
markers. Five-character base names are a review heuristic, not a rule.
No Hungarian marker is required on a function name. See the shared policy for
standard-library and SDK interoperability exceptions.

Native spelling changes must not alter wire, reflection, resource or scripting
identities. Use explicit named registrations and explicit owner callbacks
where native spelling would otherwise determine an external name.

## Descriptor and collection naming direction

Reserve a class-name suffix `Type` in LO6RS for a `CType` implementation;
prefer the described native value name plus `Type` when such a name exists.
Registration entries and portable declaration records are not descriptors.
Existing names that do not follow this direction require a deliberate migration
with preserved persistent identities, not a mechanical global replacement.
ILCPL's separate native invocation type system is outside this rule.
The governing [roadmap](../roadmap.md#owner-approved-class-representation-and-value-class-migration-2026-12-08)
tracks list/map consolidation and descriptor naming corrections.

## Qualification boundary

The naming audit of the available core compilation database examined 298
configurations, including 23 intentional negative-compilation cases. The
remaining four candidates were subsequently resolved or corrected in the
checker; the affected ten-configuration recheck was clean. The configured
core regression suite recorded 268 passes and 12 optional-integration skips
with no failures. The 16 generated documentation compilation units returned
zero naming candidates, and all 15 executable documentation contracts passed.
Subsequent contract, SDK and consumer edits received targeted qualification:
all five rebuilt contract tests, the four Node/Duktape/ncurses tests and both
independent LO6RS consumer contracts passed. The follow-up compiler inventories
of 24 SDK-enabled and 15 independent-consumer configurations were clean. All
74 Python CI utility regression tests passed. The full 280-entry run preceded
these final targeted edits; it is not a second full run on the final tree.
The Lua, Qt, Dear ImGui and PhysicsFS SDK profiles still require qualification.
The source and handwritten-documentation migration is qualified for the
examined configurations, not a proof for every uninstantiated template or
unavailable SDK. Full cross-platform CI, final-tree coverage comparison,
pinned formatting, and generated API reference regeneration remain separate
qualification tasks. Doxygen-generated trees were intentionally left unchanged
in this pass.

## Historical migration ledger

The following sections record the successive renaming checkpoints and their
verification evidence, including superseded names, counts and outstanding
items as they were recorded at each checkpoint. They are not the current
normative naming policy. Consult the current headers and shared standard
rather than copying old examples verbatim.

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

## Reflection method and private member mappings

These spellings were migrated as families, including overrides and dependent call sites. The mapping table is a migration aid, not a claim that every occurrence of a generic field name has the same C++ type.

| Previous | Current |
| --- | --- |
| `accessor_` | `m_pAccessor` |
| `active_window_` | `m_pActiveWindow` |
| `add_dynamic_property` | `addDynamicProperty` |
| `application_context_` | `m_applicationContext` |
| `array_` | `m_array` |
| `assign_native_value` | `assignNativeValue` |
| `assign_value` | `assignValue` |
| `backend_` | `m_pBackend` |
| `bases_` | `m_bases` |
| `bindings_` | `m_bindings` |
| `bitfield_get` | `bitfieldGet` |
| `bitfield_member` | `bitfieldMember` |
| `bitfield_members` | `bitfieldMembers` |
| `bitfield_set` | `bitfieldSet` |
| `blob_` | `m_blob` |
| `body_` | `m_pBody` |
| `buffer_` | `m_buffer` |
| `bytes_` | `m_bytes` |
| `can_follow_unbound_object` | `canFollowUnboundObject` |
| `candidate_head_` | `m_candidateHead` |
| `candidates_` | `m_candidates` |
| `captured_opaque_` | `m_capturedOpaque` |
| `choices_` | `m_choices` |
| `class_accessor` | `classAccessor` |
| `class_buffer_` | `m_classBuffer` |
| `class_ids_` | `m_classIds` |
| `class_limit_` | `m_classLimit` |
| `class_out_` | `m_classOut` |
| `class_remaining_` | `m_classRemaining` |
| `classes_` | `m_classes` |
| `cls_` | `m_pCls` |
| `command_` | `m_command` |
| `comparator_` | `m_comparator` |
| `compose_entries` | `composeEntries` |
| `composites_` | `m_composites` |
| `configuration_` | `m_configuration` |
| `construct_default_owned_value` | `constructDefaultOwnedValue` |
| `construct_owned_value` | `constructOwnedValue` |
| `consumed_` | `m_consumed` |
| `conversions_` | `m_conversions` |
| `copy_boxed` | `copyBoxed` |
| `copy_construct_owned_value` | `copyConstructOwnedValue` |
| `copy_dynamic_data` | `copyDynamicData` |
| `copy_reference` | `copyReference` |
| `copy_value` | `copyValue` |
| `decode_` | `m_decode` |
| `default_` | `m_default` |
| `default_value` | `defaultValue` |
| `definitions_` | `m_definitions` |
| `dependencies_` | `m_dependencies` |
| `descriptor_` | `m_pDescriptor` |
| `destroy_owned_value` | `destroyOwnedValue` |
| `direction_` | `m_direction` |
| `discovered_` | `m_discovered` |
| `dynamic_properties` | `dynamicProperties` |
| `dynamic_property` | `dynamicProperty` |
| `dynamic_snapshot` | `dynamicSnapshot` |
| `dynamic_tag_` | `m_dynamicTag` |
| `dynamic_types_` | `m_dynamicTypes` |
| `edges_` | `m_edges` |
| `edit_generic_property` | `editGenericProperty` |
| `editors_` | `m_pEditors` |
| `element_address` | `elementAddress` |
| `element_count` | `elementCount` |
| `encode_` | `m_encode` |
| `encoding_` | `m_encoding` |
| `end_` | `m_end` |
| `entries_` | `m_entries` |
| `enum_name` | `enumName` |
| `enum_value` | `enumValue` |
| `erase_dynamic_property` | `eraseDynamicProperty` |
| `escape_` | `m_escape` |
| `executable_` | `m_executable` |
| `extra_states_` | `m_extraStates` |
| `factory_` | `m_factory` |
| `fields_` | `m_fields` |
| `finalize_` | `m_finalize` |
| `fixed_extent` | `fixedExtent` |
| `format_` | `m_format` |
| `format_state_` | `m_formatState` |
| `frame_` | `m_pFrame` |
| `generated_runtime_` | `m_generatedRuntime` |
| `generated_unknown_` | `m_pGeneratedUnknown` |
| `generic_` | `m_pGeneric` |
| `generic_data` | `genericData` |
| `generic_default_` | `m_pGenericDefault` |
| `generic_edits_` | `m_genericEdits` |
| `generic_properties` | `genericProperties` |
| `grammar_` | `m_pGrammar` |
| `grouping_` | `m_grouping` |
| `groups_` | `m_groups` |
| `handle_unknown_property` | `handleUnknownProperty` |
| `header_size_` | `m_headerSize` |
| `history_` | `m_history` |
| `human_` | `m_human` |
| `identities_` | `m_identities` |
| `identity_format_` | `m_identityFormat` |
| `ids_` | `m_ids` |
| `impl_` | `m_pImpl` |
| `implementations_` | `m_implementations` |
| `indices_` | `m_indices` |
| `inferred_type_` | `m_pInferredType` |
| `integers_` | `m_integers` |
| `item_` | `m_item` |
| `layout_` | `m_layout` |
| `length_` | `m_pLength` |
| `life_` | `m_pLife` |
| `limit_` | `m_limit` |
| `list_` | `m_pList` |
| `list_index` | `listIndex` |
| `list_value` | `listValue` |
| `map_erase` | `mapErase` |
| `map_rename` | `mapRename` |
| `map_set` | `mapSet` |
| `mapped_` | `m_pMapped` |
| `max_bytes_` | `m_maxBytes` |
| `maximum_` | `m_maximum` |
| `member_` | `m_member` |
| `members_` | `m_members` |
| `metadata_` | `m_metadata` |
| `methods_` | `m_methods` |
| `mode_` | `m_mode` |
| `mutable_` | `m_mutable` |
| `mutable_ptr_` | `m_pMutablePtr` |
| `name_` | `m_name` |
| `names_` | `m_names` |
| `navigation_` | `m_navigation` |
| `needs_pool_` | `m_needsPool` |
| `nodes_` | `m_nodes` |
| `nullable_` | `m_nullable` |
| `numeric_bounds` | `numericBounds` |
| `object_from_value` | `objectFromValue` |
| `object_reference_from_value` | `objectReferenceFromValue` |
| `object_reference_kind` | `objectReferenceKind` |
| `object_target` | `objectTarget` |
| `object_value` | `objectValue` |
| `offsets_` | `m_offsets` |
| `offsets_encoding_` | `m_offsetsEncoding` |
| `opaque_` | `m_opaque` |
| `opaque_compatible_` | `m_opaqueCompatible` |
| `open_` | `m_open` |
| `order_` | `m_order` |
| `ordered_` | `m_ordered` |
| `ordered_keys` | `orderedKeys` |
| `own_` | `m_own` |
| `owned_` | `m_owned` |
| `params_` | `m_params` |
| `parent_` | `m_pParent` |
| `payload_` | `m_pPayload` |
| `pending_` | `m_pending` |
| `plan_` | `m_plan` |
| `plans_` | `m_plans` |
| `pointee_const` | `pointeeConst` |
| `population_` | `m_pPopulation` |
| `presentation_` | `m_presentation` |
| `previous_` | `m_previous` |
| `probe_` | `m_probe` |
| `profiles_` | `m_profiles` |
| `programmatic_` | `m_programmatic` |
| `properties_` | `m_properties` |
| `property_collections_` | `m_pPropertyCollections` |
| `ptr_` | `m_pPtr` |
| `published_` | `m_published` |
| `purging_` | `m_purging` |
| `read_default` | `readDefault` |
| `read_only_` | `m_readOnly` |
| `read_value` | `readValue` |
| `readable_` | `m_pReadable` |
| `reading_` | `m_reading` |
| `records_` | `m_records` |
| `recover_` | `m_recover` |
| `recovery_` | `m_pRecovery` |
| `recovery_only_` | `m_recoveryOnly` |
| `redo_` | `m_redo` |
| `referenced_class` | `referencedClass` |
| `registered_` | `m_registered` |
| `rename_dynamic_property` | `renameDynamicProperty` |
| `replace_dynamic_data` | `replaceDynamicData` |
| `replace_generic_data` | `replaceGenericData` |
| `replace_generic_property` | `replaceGenericProperty` |
| `reset_value` | `resetValue` |
| `resolve_` | `m_resolve` |
| `resources_` | `m_resources` |
| `restore_native_value` | `restoreNativeValue` |
| `restore_value` | `restoreValue` |
| `result_passing_` | `m_resultPassing` |
| `retention_` | `m_retention` |
| `runtime_` | `m_runtime` |
| `runtime_extensible_` | `m_runtimeExtensible` |
| `runtime_implementation_required_` | `m_runtimeImplementationRequired` |
| `sealed_` | `m_sealed` |
| `sections_` | `m_sections` |
| `selected_` | `m_selected` |
| `selection_` | `m_pSelection` |
| `services_` | `m_services` |
| `set_dynamic_properties` | `setDynamicProperties` |
| `set_dynamic_property` | `setDynamicProperty` |
| `setter_` | `m_setter` |
| `slots_` | `m_slots` |
| `states_` | `m_states` |
| `status_` | `m_status` |
| `storage_` | `m_pStorage` |
| `stream_provenance_` | `m_pStreamProvenance` |
| `strings_` | `m_strings` |
| `supports_direct_native_assignment` | `supportsDirectNativeAssignment` |
| `supports_owned_value` | `supportsOwnedValue` |
| `target_list` | `targetList` |
| `topology_` | `m_topology` |
| `translations_` | `m_translations` |
| `types_` | `m_types` |
| `undo_` | `m_undo` |
| `unknown_bases_` | `m_unknownBases` |
| `unknown_classes_` | `m_unknownClasses` |
| `unknown_property_sets_` | `m_unknownPropertySets` |
| `unresolved_classes_` | `m_unresolvedClasses` |
| `used_` | `m_used` |
| `validate_boxed` | `validateBoxed` |
| `value_` | `m_value` |
| `values_` | `m_values` |
| `visit_mapped_values` | `visitMappedValues` |
| `visit_resource_references` | `visitResourceReferences` |
| `work_` | `m_work` |
| `write_value` | `writeValue` |
| `element_` | `m_pElement` |
| `key_` | `m_pKey` |
| `type_` | `m_pType` |
| `component_` | `m_pComponent` |

## Scope-sensitive members and reflection API

Some legacy spellings mapped to different names according to whether they represented values, references or pointers. These mappings record the selected family changes rather than suggesting a global search-and-replace.

| Previous | Current |
| --- | --- |
| `active_` | `active_indices` |
| `active_` | `m_active` |
| `add_managed_property` | `addManagedProperty` |
| `add_metadata` | `addMetadata` |
| `add_method` | `addMethod` |
| `add_profile` | `addProfile` |
| `add_property` | `addProperty` |
| `add_property_metadata` | `addPropertyMetadata` |
| `add_runtime_property` | `addRuntimeProperty` |
| `applying_` | `m_applying` |
| `begin_` | `m_begin` |
| `c_` | `m_context` |
| `class_info` | `GetClassInfo` |
| `collection_` | `m_collection` |
| `collection_` | `m_pCollection` |
| `const_` | `m_constAddress` |
| `const_` | `m_isConst` |
| `context_` | `m_context` |
| `context_` | `m_pContext` |
| `count_` | `m_count` |
| `count_` | `m_pCount` |
| `counts_` | `m_counts` |
| `dynamic_` | `m_dynamic` |
| `dynamic_` | `m_pDynamic` |
| `element_type` | `elementType` |
| `f_` | `m_configuration` |
| `f_` | `m_format` |
| `file_` | `m_file` |
| `find_metadata` | `findMetadata` |
| `framing_` | `m_framing` |
| `framing_` | `m_pFraming` |
| `generated_runtime_factory` | `generatedRuntimeFactory` |
| `generated_unknown_factory` | `generatedUnknownFactory` |
| `has_item_` | `m_pHasItem` |
| `header_` | `m_header` |
| `header_` | `m_pHeader` |
| `in_` | `m_in` |
| `index_` | `m_index` |
| `index_` | `m_pIndex` |
| `inferred_bases_` | `m_inferredBases` |
| `initial_` | `m_initial` |
| `inner_` | `m_pInner` |
| `invoke_` | `m_invoke` |
| `is_a` | `isA` |
| `is_const` | `isConst` |
| `is_published` | `isPublished` |
| `is_runtime` | `isRuntime` |
| `key_type` | `keyType` |
| `lists_` | `m_lists` |
| `m_end` | `m_pEnd` |
| `m_item` | `m_pItem` |
| `mapped_type` | `mappedType` |
| `mark_recovery_only` | `markRecoveryOnly` |
| `mark_runtime_extensible` | `markRuntimeExtensible` |
| `max_` | `m_max` |
| `metadata_values` | `metadataValues` |
| `min_` | `m_min` |
| `native_` | `m_pNative` |
| `native_type` | `nativeType` |
| `object_` | `m_object` |
| `objects_` | `m_objects` |
| `out_` | `m_out` |
| `own_methods` | `ownMethods` |
| `own_properties` | `ownProperties` |
| `prefix_` | `m_pPrefix` |
| `read_` | `m_read` |
| `read_only` | `readOnly` |
| `recovery_only` | `recoveryOnly` |
| `require_unpublished` | `requireUnpublished` |
| `result_` | `m_pResult` |
| `result_` | `m_result` |
| `runtime_address` | `runtimeAddress` |
| `session_` | `m_pSession` |
| `session_` | `m_session` |
| `set_factory` | `setFactory` |
| `set_generated_bridges` | `setGeneratedBridges` |
| `source_` | `m_pSource` |
| `source_` | `m_source` |
| `static_class_info` | `GetStaticClassInfo` |
| `type_descriptor` | `typeDescriptor` |
| `validate_factory_result` | `validateFactoryResult` |
| `validate_property_metadata` | `validatePropertyMetadata` |
| `validate_runtime_definition` | `validateRuntimeDefinition` |
| `validate_runtime_instance` | `validateRuntimeInstance` |

## Central type families

| Previous | Current |
| --- | --- |
| `Allocated` | `CAllocated` |
| `Allocator` | `CAllocator` |
| `Backend` | `CBackend` |
| `Binary` | `CBinary` |
| `Change` | `CChange` |
| `Codec` | `CCodec` |
| `Context` | `CContext` |
| `Deleter` | `CDeleter` |
| `Description` | `CDescription` |
| `Error` | `CError` |
| `Format` | `CFormat` |
| `History` | `CHistory` |
| `Image` | `CImage` |
| `Name` | `CName` |
| `Parameter` | `CParameter` |
| `ProviderResource` | `CProviderResource` |
| `Session` | `CSession` |
| `Text` | `CText` |
| `Wire` | `CWire` |

## Nested and generated type families

| Previous | Current |
| --- | --- |
| `Applied` | `CApplied` |
| `CloseFile` | `CCloseFile` |
| `Composite` | `CComposite` |
| `Conversion` | `CConversion` |
| `Dependencies` | `CDependencies` |
| `Entry` | `CEntry` |
| `Field` | `CField` |
| `FreeList` | `CFreeList` |
| `Impl` | `CImpl` |
| `MethodBinding` | `CMethodBinding` |
| `Operation` | `COperation` |
| `Parsed` | `CParsed` |
| `Pending` | `CPending` |
| `Population` | `CPopulation` |
| `Record` | `CRecord` |
| `Runtime` | `CRuntime` |
| `Slot` | `CSlot` |
| `Snapshot` | `CSnapshot` |
| `Trial` | `CTrial` |
| `Unknown` | `CUnknown` |
| `Value` | `CValue` |

Six reflected fixture registrations now explicitly pass the original `Record` or `Entry` programmatic name to `LO6RS_BEGIN_CLASS_NAMED`. The C++ prefix must not alter either wire spelling.

## Qualification and remaining work

The targeted core GCC regression set passes after both library-type and
enumerator migrations (12 tests). Five additional tests cover generated
bridges, the generated placeholder link, unknown classes, localization and
class publication. A lexical comparison of changed C++ files found no changes
to explicit string literals. This is not a proof of serialization or macro
compatibility; full regression and cross-platform qualification are still
required. Remaining nonconforming methods, public aggregate fields, constants, local and parameter pointer names, and test/example declarations require further review. The pinned formatter,
Doxygen, and qualified mandatory naming checks remain outstanding.

The next tranche migrated the listed reflection/serialization method families and private member spellings. Ten rebuilt core regression cases passed. Explicit string literals were compared against the preceding commit and did not change. Other method families, aggregate fields, local pointers and remaining generic types still need audit.

At migration completion, rename this guide to `docs/development/naming-conventions.md`, update every inbound link, and revise it into a permanent conventions/reference page rather than an ongoing migration status report. Retain useful old-to-new API mappings as historical compatibility guidance. Do not mark the migration complete before the source, documentation and qualification gates are satisfied.

The scope-sensitive tranche also passed the same ten rebuilt core tests, including generated bridge and unknown-class handling. The lexical string-literal check covered 187 changed C++ files without changed explicit string literals.

The central type-family tranche passed eleven rebuilt GCC regression tests; the demo compiled and the optional Node implementation passed a GCC syntax check using actual Node-API headers.

The nested-type tranche passed seventeen rebuilt GCC regression cases, including configured binary, stream components, contextual sequences, generated bridges and scripting extensions. GCC and Clang syntax checks of the Node implementation and Clang strict syntax checks of the codec test also passed. A lexical public-header scan found all 243 detected LO6RS class/struct/union declaration occurrences and all 77 ILCPL occurrences have a `C` prefix (scoped enums and the `PLACEHOLDER` macro argument excluded). No old trailing-underscore member identifiers remain in the public header scan, apart from token-pasting fragments. This is not a complete naming audit. The final type tranche preserved every existing source string literal, with six new explicit class name arguments as described above.

## Local and parameter naming tranche

The compiler-resolved pass migrated 396 LO6RS declarations (390 pointer names and six other local/parameter names) in 99 C++ files. Declarations with unaccounted-for same-spelled tokens in their enclosing scope were conservatively skipped. The first contextual-sequence parse lacked the generated header, so it was excluded from the symbol pass, but the configured CMake build and contextual-sequence test passed. Twenty rebuilt GCC CTest entries (16 unit executables and four grouped contracts), including generated bridges, serialization, catalog and presentation, passed. Explicit string literals were preserved. Remaining translation units and unresolved scopes require audit.

## Literal public-header declaration guard

The previous lexical inventory missed declarations whose name was followed by `final` or other declaration syntax. A stricter regression-tested scanner now detects those declarations and specializations. The following 39 spellings were corrected (the explicit `lo6rs::metadata::Node` reflected name is unchanged).

| Previous | Current |
| --- | --- |
| `BasicResourceList` | `CBasicResourceList` |
| `CRuntimeDefined_Internal` | `CRuntimeDefinedInternal` |
| `CUnknown_Internal` | `CUnknownInternal` |
| `ClassResourceList` | `CClassResourceList` |
| `CountedCollection` | `CCountedCollection` |
| `DefaultHeader` | `CDefaultHeader` |
| `DelimitedDecimalInteger` | `CDelimitedDecimalInteger` |
| `EvidenceOutput` | `CEvidenceOutput` |
| `FixedField` | `CFixedField` |
| `FramedGraphEnvelope` | `CFramedGraphEnvelope` |
| `FramedInteger` | `CFramedInteger` |
| `FramedString` | `CFramedString` |
| `HexString` | `CHexString` |
| `ImGuiBackend` | `CImGuiBackend` |
| `IndexCodec` | `CIndexCodec` |
| `InputBuffer` | `CInputBuffer` |
| `IntegerCodec` | `CIntegerCodec` |
| `LengthField` | `CLengthField` |
| `LengthString` | `CLengthString` |
| `MarkedCollection` | `CMarkedCollection` |
| `NcursesBackend` | `CNcursesBackend` |
| `PhysFSFilesystem` | `CPhysFSFilesystem` |
| `PooledString` | `CPooledString` |
| `PositionalField` | `CPositionalField` |
| `QtBackend` | `CQtBackend` |
| `QuotedField` | `CQuotedField` |
| `QuotedString` | `CQuotedString` |
| `RecoveryProvenance` | `CRecoveryProvenance` |
| `RegistryList` | `CRegistryList` |
| `ResourceIndexType` | `CResourceIndexType` |
| `StreamValueSession` | `CStreamValueSession` |
| `StringDictionary` | `CStringDictionary` |
| `TableGraphEnvelope` | `CTableGraphEnvelope` |
| `TerminatedString` | `CTerminatedString` |
| `TerminatorField` | `CTerminatorField` |
| `TextCollection` | `CTextCollection` |
| `TreeCaptureInput` | `CTreeCaptureInput` |
| `physfs_detail::Input` | `physfs_detail::CInput` |
| `metadata::Node` | `metadata::CNode` |

The CI formatting job checks both public header trees using the new guard. It permits the exact `lo6rs::memory::any` standard-compatible class and ignores preprocessor-generated types and external qualified names. The expanded `.clang-tidy` configuration remains advisory. A zero-result lexical scan is not proof of complete naming compliance; members, methods, locals, fixtures, constants and macro-generated identifiers still need review.

Eight rebuilt GCC regression entries (including metadata, generated bridges, and stream components) passed after these corrections. The six public-type guard tests and four policy synchronization tests also passed. Optional backend SDK builds and the pinned formatter and documentation generator remain unqualified.

## Resource, editor, and reflection-name API families

A compiler-derived sample of 20 LO6RS translation units at `2ebd0e9` found
1,239 candidate naming violations, including 397 unprefixed fields, one
incorrectly prefixed pointer field, 553 snake_case methods, 52 static/global
names and 80 local/parameter pointers in public headers. Some are required
interop names; this is a triage inventory, not a complete conformance count.
The sample excluded SDK-dependent and uninstantiated declarations.

This tranche renames the following project-owned method families and the
listed reflection-name fields. Free-function counterparts, required external
names and format function-pointer fields need distinct treatment. Explicit
source string literals were identical across all 184 modified C++ files;
that comparison alone does not establish macro-derived wire compatibility.

| Previous | Current |
| --- | --- |
| `find_id()` | `findId()` |
| `find_canonical_id()` | `findCanonicalId()` |
| `valid_id()` | `validId()` |
| `item_name()` | `itemName()` |
| `item_address()` | `itemAddress()` |
| `copy_item()` | `copyItem()` |
| `assign_item()` | `assignItem()` |
| `erase_id()` | `eraseId()` |
| `insert_value()` | `insertValue()` |
| `ordered_ids()` | `orderedIds()` |
| `resident_count()` | `residentCount()` |
| `preload_all()` | `preloadAll()` |
| `purge_candidate_count()` | `purgeCandidateCount()` |
| `unlink_candidate()` | `unlinkCandidate()` |
| `update_candidate()` | `updateCandidate()` |
| `load_resource()` | `loadResource()` |
| `pool_requirement()` | `poolRequirement()` |
| `needs_pool()` | `needsPool()` |
| `canonical_slot()` | `canonicalSlot()` |
| `empty_slot()` | `emptySlot()` |
| `index_token()` | `indexToken()` |
| `contains_alias()` | `containsAlias()` |
| `choose_list_item()` | `chooseListItem()` |
| `choose_object()` | `chooseObject()` |
| `clear_history()` | `clearHistory()` |
| `composite_named()` | `compositeNamed()` |
| `composite_text()` | `compositeText()` |
| `edit_bitfield()` | `editBitfield()` |
| `edit_bitfield_text()` | `editBitfieldText()` |
| `edit_composite()` | `editComposite()` |
| `edit_composite_interactively()` | `editCompositeInteractively()` |
| `edit_composite_text()` | `editCompositeText()` |
| `edit_element()` | `editElement()` |
| `edit_generic_text()` | `editGenericText()` |
| `edit_interactively()` | `editInteractively()` |
| `edit_path()` | `editPath()` |
| `edit_path_text()` | `editPathText()` |
| `edit_promoted()` | `editPromoted()` |
| `edit_text()` | `editText()` |
| `erase_element()` | `eraseElement()` |
| `erase_generic()` | `eraseGeneric()` |
| `erase_map_entry()` | `eraseMapEntry()` |
| `erase_path()` | `erasePath()` |
| `follow_path()` | `followPath()` |
| `generic_add()` | `genericAdd()` |
| `generic_erase()` | `genericErase()` |
| `generic_fields()` | `genericFields()` |
| `generic_get()` | `genericGet()` |
| `generic_keys()` | `genericKeys()` |
| `generic_set()` | `genericSet()` |
| `insert_default()` | `insertDefault()` |
| `insert_element()` | `insertElement()` |
| `insert_path()` | `insertPath()` |
| `insert_path_text()` | `insertPathText()` |
| `list_choices()` | `listChoices()` |
| `locate_path()` | `locatePath()` |
| `object_choices()` | `objectChoices()` |
| `object_names()` | `objectNames()` |
| `prompt_inferred()` | `promptInferred()` |
| `prompt_text()` | `promptText()` |
| `rename_map_key()` | `renameMapKey()` |
| `select_view()` | `selectView()` |
| `set_bitfield()` | `setBitfield()` |
| `get_bitfield()` | `getBitfield()` |
| `set_map_entry()` | `setMapEntry()` |
| `try_specialized_editor()` | `trySpecializedEditor()` |
| `readable_format()` | `readableFormat()` |
| `require_editable()` | `requireEditable()` |
| `require_no_group()` | `requireNoGroup()` |
| `require_addressable()` | `requireAddressable()` |
| `reserve_hint()` | `reserveHint()` |
| `encode_classes()` | `encodeClasses()` |
| `decode_classes()` | `decodeClasses()` |
| `validate_dynamic_types()` | `validateDynamicTypes()` |
| `custom_components()` | `customComponents()` |
| `uses_string_dictionary()` | `usesStringDictionary()` |
| `validate_dependencies()` | `validateDependencies()` |
| `validate_payload_dependencies()` | `validatePayloadDependencies()` |
| `collect_populations()` | `collectPopulations()` |
| `collect_fields()` | `collectFields()` |
| `capture_root()` | `captureRoot()` |
| `capture_bodies()` | `captureBodies()` |
| `captured_provenance()` | `capturedProvenance()` |
| `finish_streamed_body()` | `finishStreamedBody()` |
| `finalization_order()` | `finalizationOrder()` |
| `publish_definitions()` | `publishDefinitions()` |
| `publish_owned()` | `publishOwned()` |
| `prepare_recovery()` | `prepareRecovery()` |
| `seed_recovery()` | `seedRecovery()` |
| `infer_bases()` | `inferBases()` |
| `infer_properties()` | `inferProperties()` |
| `inferred_definition()` | `inferredDefinition()` |
| `install_inline_services()` | `installInlineServices()` |
| `install_relationship_services()` | `installRelationshipServices()` |
| `has_identity_bindings()` | `hasIdentityBindings()` |
| `has_read_identity_context()` | `hasReadIdentityContext()` |
| `has_representation_services()` | `hasRepresentationServices()` |
| `has_traversal_services()` | `hasTraversalServices()` |
| `CName::programmatic`, `CName::human` | `m_programmatic`, `m_human` |
| `CEnumLabel::programmatic`, `CEnumLabel::human` | `m_programmatic`, `m_human` |
| `metadata::CNode::programmatic`, `metadata::CNode::human` | `m_programmatic`, `m_human` |
| `CSerializedField::human`, `custom_write`, `custom_stage` | `m_human`, `m_customWrite`, `m_customStage` |
| `CCompatibilityProfile::serialized_class_name` | `m_serializedClassName` |

Fourteen rebuilt GCC regression entries passed (including the grouped catalog
and presentation contracts, metadata, generated bridges, name validation,
compatibility and static enums). The demo compiled; Clang syntax checks of
Node and ALife behavior sources passed. Both mandatory public-type and policy
sync checks passed, as did their ten regression tests. The full parent suite,
SDK profiles, exact formatting and generated references remain unqualified.

## Nested enumeration completion and audit comparison

Repeating the same 20-translation-unit audit after the resource/editor/name
API tranche reduced candidate findings from 1,239 to 1,056. The public-header
subset changed from 397 to 391 unprefixed fields and 553 to 376 snake_case
methods; the one misprefixed pointer member, 52 static/global names and 80
local/parameter pointers were unchanged. These are sampled candidate counts,
not proof that every issue is real or that every declaration was examined.

The public naming guard now checks literal scoped enumerations and enumerator
capitalization, including nested definitions. It caught thirteen previously
missed enum values in four LO6RS enumerations: `CObjectWriteTraversal::State`,
`CHistory::Replay`, `CGenericValue::Kind` and `CNameDirectory::Publication`.
These values have been uppercased with their qualified C++ references. No
wire strings were intentionally changed. This guard still does not cover
macro-generated enumerators or all other identifier categories.

The unchanged ILCPL source was rechecked with its full 40-test CTest suite;
all tests passed. The extended public naming guard has eight regression tests
and passes both public-header trees.

After the nested enum corrections, the rebuilt graph, unknown-value, catalog
and presentation regressions all passed. Explicit string literals remained
identical in the ten C++ files changed by that tranche. The mandatory lexical
checks are still narrower than the full shared naming policy. The permanent
`naming-conventions.md` rename remains gated on migration completion.

## Serialization, reflection and invocation method families

The next tranche migrates distinctive method families, preserving shared free
function names, callback fields, standard overrides and stringified names.

| Previous method | Current method |
| --- | --- |
| `accepts_opaque()` | `acceptsOpaque()` |
| `active_setters()` | `activeSetters()` |
| `add_dynamic()` | `addDynamic()` |
| `add_generic_text()` | `addGenericText()` |
| `append_named()` | `appendNamed()` |
| `application_context()` | `applicationContext()` |
| `apply_batch()` | `applyBatch()` |
| `at_field()` | `atField()` |
| `attach_metadata()` | `attachMetadata()` |
| `attach_root_provenance()` | `attachRootProvenance()` |
| `authorize_classes()` | `authorizeClasses()` |
| `begin_definition()` | `beginDefinition()` |
| `begin_item()` | `beginItem()` |
| `bind_receiver()` | `bindReceiver()` |
| `bind_string()` | `bindString()` |
| `bind_view()` | `bindView()` |
| `bitfield_value()` | `bitfieldValue()` |
| `body_mode()` | `bodyMode()` |
| `boundary_contract()` | `boundaryContract()` |
| `budgets_explicit_table_ids()` | `budgetsExplicitTableIds()` |
| `capture_opaque()` | `captureOpaque()` |
| `capture_record()` | `captureRecord()` |
| `check_definition()` | `checkDefinition()` |
| `collect_value()` | `collectValue()` |
| `commit_dynamic_structure()` | `commitDynamicStructure()` |
| `commit_generic_structure()` | `commitGenericStructure()` |
| `component_envelope()` | `componentEnvelope()` |
| `construct_known()` | `constructKnown()` |
| `construct_native_copy()` | `constructNativeCopy()` |
| `contains_inline()` | `containsInline()` |
| `decode_extra()` | `decodeExtra()` |
| `decode_sections()` | `decodeSections()` |
| `decode_strings()` | `decodeStrings()` |
| `decode_value()` | `decodeValue()` |
| `depth_slot()` | `depthSlot()` |
| `destroy_group()` | `destroyGroup()` |
| `dynamic_entry()` | `dynamicEntry()` |
| `edit_value()` | `editValue()` |
| `emit_class()` | `emitClass()` |
| `encode_extra()` | `encodeExtra()` |
| `encode_object()` | `encodeObject()` |
| `encode_sections()` | `encodeSections()` |
| `encode_strings()` | `encodeStrings()` |
| `erase_dynamic()` | `eraseDynamic()` |
| `expect_byte()` | `expectByte()` |
| `finalize_unknown_definitions()` | `finalizeUnknownDefinitions()` |
| `find_implementation()` | `findImplementation()` |
| `finish_body()` | `finishBody()` |
| `finish_document()` | `finishDocument()` |
| `flatten_impl()` | `flattenImpl()` |
| `forest_provenance()` | `forestProvenance()` |
| `format_context()` | `formatContext()` |
| `from_rows()` | `fromRows()` |
| `get_index()` | `getIndex()` |
| `has_item()` | `hasItem()` |
| `has_runtime_implementation()` | `hasRuntimeImplementation()` |
| `header_size()` | `headerSize()` |
| `identity_encoding()` | `identityEncoding()` |
| `identity_format()` | `identityFormat()` |
| `implement_method()` | `implementMethod()` |
| `index_records()` | `indexRecords()` |
| `inferred_field()` | `inferredField()` |
| `inline_definitions()` | `inlineDefinitions()` |
| `inline_graph_codec()` | `inlineGraphCodec()` |
| `integer_encoding()` | `integerEncoding()` |
| `intern_string()` | `internString()` |
| `invoke_callable()` | `invokeCallable()` |
| `invoke_defaults()` | `invokeDefaults()` |
| `invoke_text()` | `invokeText()` |
| `is_null()` | `isNull()` |
| `is_runtime_extensible()` | `isRuntimeExtensible()` |
| `item_begin_read()` | `itemBeginRead()` |
| `item_begin_write()` | `itemBeginWrite()` |
| `item_end_read()` | `itemEndRead()` |
| `item_end_write()` | `itemEndWrite()` |
| `known_class()` | `knownClass()` |
| `layout_codec()` | `layoutCodec()` |
| `lookup_string()` | `lookupString()` |
| `name_of()` | `nameOf()` |
| `native_base()` | `nativeBase()` |
| `native_compose()` | `nativeCompose()` |
| `native_default_value()` | `nativeDefaultValue()` |
| `native_grammar()` | `nativeGrammar()` |
| `native_property()` | `nativeProperty()` |
| `native_read_default()` | `nativeReadDefault()` |
| `node_count()` | `nodeCount()` |
| `opaque_format_id()` | `opaqueFormatId()` |
| `opaque_provenance()` | `opaqueProvenance()` |
| `own_fields()` | `ownFields()` |
| `packed_size()` | `packedSize()` |
| `parse_body()` | `parseBody()` |
| `parse_document()` | `parseDocument()` |
| `path_token()` | `pathToken()` |
| `preserves_opaque_values()` | `preservesOpaqueValues()` |
| `prove_property()` | `proveProperty()` |
| `put_index()` | `putIndex()` |
| `quoted_spelling()` | `quotedSpelling()` |
| `read_class()` | `readClass()` |
| `read_count()` | `readCount()` |
| `read_edge()` | `readEdge()` |
| `read_integer()` | `readInteger()` |
| `read_layout_space()` | `readLayoutSpace()` |
| `read_node()` | `readNode()` |
| `read_object_bounded()` | `readObjectBounded()` |
| `read_order()` | `readOrder()` |
| `read_root()` | `readRoot()` |
| `read_staged_bodies()` | `readStagedBodies()` |
| `read_streamed_bodies()` | `readStreamedBodies()` |
| `recovery_kind()` | `recoveryKind()` |
| `register_methods()` | `registerMethods()` |
| `register_object()` | `registerObject()` |
| `remember_embedded()` | `rememberEmbedded()` |
| `rename_dynamic()` | `renameDynamic()` |
| `render_into()` | `renderInto()` |
| `requests_unknown_recovery()` | `requestsUnknownRecovery()` |
| `require_recovery_profile()` | `requireRecoveryProfile()` |
| `required_parameters()` | `requiredParameters()` |
| `requires_document_end()` | `requiresDocumentEnd()` |
| `requires_runtime_implementation()` | `requiresRuntimeImplementation()` |
| `restore_native()` | `restoreNative()` |
| `retain_identity()` | `retainIdentity()` |
| `return_passing()` | `returnPassing()` |
| `return_type()` | `returnType()` |
| `root_pointer()` | `rootPointer()` |
| `root_provenance()` | `rootProvenance()` |
| `row_bytes()` | `rowBytes()` |
| `scan_value()` | `scanValue()` |
| `section_dependencies()` | `sectionDependencies()` |
| `select_readable()` | `selectReadable()` |
| `semantic_encoding()` | `semanticEncoding()` |
| `sequence_element()` | `sequenceElement()` |
| `shape_read()` | `shapeRead()` |
| `shape_write()` | `shapeWrite()` |
| `shared_at()` | `sharedAt()` |
| `shared_root()` | `sharedRoot()` |
| `source_files()` | `sourceFiles()` |
| `staged_bodies()` | `stagedBodies()` |
| `string_read()` | `stringRead()` |
| `string_write()` | `stringWrite()` |
| `tag_type()` | `tagType()` |
| `unknown_property_sets()` | `unknownPropertySets()` |
| `use_human_name()` | `useHumanName()` |
| `validate_preserved_header()` | `validatePreservedHeader()` |
| `write_class()` | `writeClass()` |
| `write_count()` | `writeCount()` |
| `write_files()` | `writeFiles()` |
| `write_integer()` | `writeInteger()` |
| `write_layout_space()` | `writeLayoutSpace()` |
| `write_order()` | `writeOrder()` |
| `write_payload()` | `writePayload()` |

The configured binary, stream components, generated bridges, compositional
types, editor, formats, graph, catalogs, scripting and runtime-value GCC
regressions passed (10/10); the ALife demo compiled. The complete parent
regression matrix remains outstanding.

## Public configuration, context and descriptor fields

The next tranche applies the member and pointer conventions to distinctive
aggregate field spellings across serialization configuration, operation
contexts, unknown-property metadata, and format callbacks. References were
resolved from sampled compiler translation units, with access-only fallback
for distinctive field names. Shared method and free-function spellings were
left for separate migration.

| Previous field | Current field |
| --- | --- |
| `allow_graph_class` | `m_allowGraphClass` |
| `allow_unknown_graph_class` | `m_allowUnknownGraphClass` |
| `assignment` | `m_assignment` |
| `binary_document` | `m_pBinaryDocument` |
| `candidate_value_equivalent` | `m_pCandidateValueEquivalent` |
| `capture_unknown_metadata` | `m_captureUnknownMetadata` |
| `class_names` | `m_classNames` |
| `class_version` | `m_classVersion` |
| `class_versions` | `m_classVersions` |
| `closing` | `m_closing` |
| `codec_format` | `m_pCodecFormat` |
| `collection_close` | `m_collectionClose` |
| `collection_component` | `m_pCollectionComponent` |
| `collection_counts` | `m_collectionCounts` |
| `collection_open` | `m_collectionOpen` |
| `collections` | `m_pCollections` |
| `components` | `m_components` |
| `const_objects` | `m_constObjects` |
| `count_component` | `m_pCountComponent` |
| `declared_class` | `m_pDeclaredClass` |
| `defer_unknown_population` | `m_deferUnknownPopulation` |
| `definition_separator` | `m_pDefinitionSeparator` |
| `depth` | `m_depth` |
| `describe_type` | `m_describeType` |
| `digits` | `m_digits` |
| `discover_object` | `m_discoverObject` |
| `enum_names` | `m_enumNames` |
| `envelope` | `m_envelope` |
| `evolution` | `m_evolution` |
| `exponent` | `m_exponent` |
| `extra_names` | `m_extraNames` |
| `extra_section_offsets` | `m_extraSectionOffsets` |
| `extra_sections` | `m_extraSections` |
| `field_component` | `m_pFieldComponent` |
| `field_end` | `m_pFieldEnd` |
| `field_layout` | `m_pFieldLayout` |
| `field_payload_read` | `m_pFieldPayloadRead` |
| `field_payload_write` | `m_pFieldPayloadWrite` |
| `fixed_bytes` | `m_fixedBytes` |
| `framing` | `m_framing` |
| `from_script` | `m_fromScript` |
| `graph_allocate_identity` | `m_pGraphAllocateIdentity` |
| `graph_body_read` | `m_pGraphBodyRead` |
| `graph_body_write` | `m_pGraphBodyWrite` |
| `graph_construct_read` | `m_pGraphConstructRead` |
| `graph_envelope` | `m_pGraphEnvelope` |
| `graph_envelope_read` | `m_pGraphEnvelopeRead` |
| `graph_envelope_write` | `m_pGraphEnvelopeWrite` |
| `graph_identity_context` | `m_graphIdentityContext` |
| `graph_parameters_write` | `m_pGraphParametersWrite` |
| `graph_reference_read` | `m_pGraphReferenceRead` |
| `graph_reference_write` | `m_pGraphReferenceWrite` |
| `header_component` | `m_pHeaderComponent` |
| `header_spelling` | `m_headerSpelling` |
| `hinted` | `m_hinted` |
| `indentation` | `m_indentation` |
| `inline_graph` | `m_pInlineGraph` |
| `instance_count` | `m_instanceCount` |
| `internal_name` | `m_internalName` |
| `interpreted` | `m_interpreted` |
| `keep_open` | `m_keepOpen` |
| `legacy_resource_name_domain` | `m_legacyResourceNameDomain` |
| `legacy_resource_names` | `m_legacyResourceNames` |
| `load_graph_class` | `m_loadGraphClass` |
| `m_integers` | `m_pIntegers` |
| `magic` | `m_magic` |
| `max_blob_bytes` | `m_maxBlobBytes` |
| `max_collection` | `m_maxCollection` |
| `max_depth` | `m_maxDepth` |
| `max_graph_bytes` | `m_maxGraphBytes` |
| `max_string` | `m_maxString` |
| `missing_required_metadata` | `m_missingRequiredMetadata` |
| `native_class` | `m_pNativeClass` |
| `negative` | `m_negative` |
| `new_field` | `m_pNewField` |
| `object_close` | `m_objectClose` |
| `object_identity` | `m_objectIdentity` |
| `object_ids` | `m_objectIds` |
| `object_open` | `m_objectOpen` |
| `observed_instances` | `m_observedInstances` |
| `opaque_context` | `m_opaqueContext` |
| `palette` | `m_palette` |
| `pixels` | `m_pixels` |
| `promote_unknown_properties` | `m_promoteUnknownProperties` |
| `promoted` | `m_pPromoted` |
| `purging` | `m_purging` |
| `queued` | `m_queued` |
| `read_dependencies` | `m_readDependencies` |
| `read_document` | `m_pReadDocument` |
| `read_graph_reference` | `m_readGraphReference` |
| `read_identity` | `m_pReadIdentity` |
| `read_object_edge` | `m_readObjectEdge` |
| `read_object_value` | `m_readObjectValue` |
| `read_space` | `m_pReadSpace` |
| `require_original_graph_for_opaque` | `m_requireOriginalGraphForOpaque` |
| `resolve_object` | `m_resolveObject` |
| `resource_names` | `m_resourceNames` |
| `revision` | `m_revision` |
| `roles` | `m_roles` |
| `schema_strings` | `m_schemaStrings` |
| `schemas` | `m_schemas` |
| `section_offsets` | `m_sectionOffsets` |
| `section_order` | `m_sectionOrder` |
| `sequence_begin_context_read` | `m_pSequenceBeginContextRead` |
| `sequence_begin_context_write` | `m_pSequenceBeginContextWrite` |
| `sequence_depth` | `m_sequenceDepth` |
| `sequence_item_prefix_read` | `m_pSequenceItemPrefixRead` |
| `sequence_item_prefix_write` | `m_pSequenceItemPrefixWrite` |
| `settings` | `m_settings` |
| `signedness` | `m_signedness` |
| `spelling` | `m_spelling` |
| `stream_collections` | `m_pStreamCollections` |
| `stream_graph_envelope` | `m_pStreamGraphEnvelope` |
| `stream_provenance` | `m_pStreamProvenance` |
| `stream_text_syntax` | `m_pStreamTextSyntax` |
| `stream_values` | `m_pStreamValues` |
| `string_offsets` | `m_stringOffsets` |
| `suggested_type` | `m_pSuggestedType` |
| `to_script` | `m_toScript` |
| `translated` | `m_translated` |
| `tree_body_read` | `m_pTreeBodyRead` |
| `tree_body_write` | `m_pTreeBodyWrite` |
| `tree_class_context_read` | `m_pTreeClassContextRead` |
| `tree_class_context_write` | `m_pTreeClassContextWrite` |
| `tree_construct_read` | `m_pTreeConstructRead` |
| `tree_embedded_parameters_read` | `m_pTreeEmbeddedParametersRead` |
| `tree_parameters_write` | `m_pTreeParametersWrite` |
| `type_owner` | `m_pTypeOwner` |
| `unknown_base` | `m_pUnknownBase` |
| `unknown_base_for` | `m_unknownBaseFor` |
| `unknown_class` | `m_pUnknownClass` |
| `unknown_class_name` | `m_unknownClassName` |
| `unknown_definitions` | `m_pUnknownDefinitions` |
| `unknown_fallback` | `m_unknownFallback` |
| `unknown_fields` | `m_unknownFields` |
| `unknown_property_candidates` | `m_unknownPropertyCandidates` |
| `unknown_root_base` | `m_pUnknownRootBase` |
| `unresolved_class` | `m_unresolvedClass` |
| `validated` | `m_validated` |
| `value_components` | `m_valueComponents` |
| `write_object_edge` | `m_writeObjectEdge` |
| `write_opaque_graph_reference` | `m_writeOpaqueGraphReference` |

All twelve rebuilt GCC regressions passed, including the configured binary,
stream components, contextual-sequence and framed unknown-value suites. The
ALife demo compiled. The eighteen representative Clang syntax checks passed
(with the correct configuration header for each specialized format).

## Aggregate fields: recovered and qualified tranche

The 218-field recovery patch has been reconciled with the template-dependent
call sites, followed by eleven additional fields in filesystem discovery and
script class declarations. Adapter consumers use the new token and description
field names. ALife's native creature coordinates are still unrenamed; its
distance helper has an overload for the newly named `CPoint2<int>` coordinates.
The explicit string/character literal sequences in 208 affected C++ files
were unchanged. This does not prove macro-derived wire-name compatibility.

Sixteen rebuilt GCC core CTest entries passed, including configured binary,
stream components, graph, contextual sequences, framed unknown recovery,
metadata, geometry, filesystem catalog and script class declarations.
Both actual LO6RS JavaScript conformance tests passed (Node/V8 with its
SDK, Duktape using the existing explicit Debian 2.7 ABI option). The
expanded Clang syntax sweep corrected outstanding references; both adapter
implementations passed strict syntax checks. Lua's headers were unavailable.
The full core build was interrupted in favor of targeted builds, and the
full test suite and CI matrix have not been qualified.

| Declaring type | Previous member | New member |
| --- | --- | --- |
| `CBinaryConfiguration` | `index_component` | `m_pIndexComponent` |
| `CBinaryConfiguration` | `indices` | `m_indices` |
| `CBinaryConfiguration` | `integers` | `m_integers` |
| `CBinaryConfiguration` | `references` | `m_references` |
| `CBinaryConfiguration` | `sections` | `m_sections` |
| `CBinaryConfiguration` | `strings` | `m_strings` |
| `COperation` | `context` | `m_context` |
| `COperation` | `session` | `m_session` |
| `CParsed` | `info` | `m_info` |
| `CParsed` | `objects` | `m_objects` |
| `CDocumentTransport` | `extent` | `m_extent` |
| `CParsedSections` | `header` | `m_header` |
| `CParsedSections` | `sections` | `m_sections` |
| `CStreamBinaryHeader` | `flags` | `m_flags` |
| `CStreamBinaryHeader` | `offsets` | `m_offsets` |
| `CStreamBinaryHeader` | `total` | `m_total` |
| `CBinaryClassLayout` | `name` | `m_name` |
| `CBinaryClassLayout` | `parent` | `m_parent` |
| `CBinaryClassLayout` | `properties` | `m_properties` |
| `CBinaryDocumentInfo` | `classes` | `m_classes` |
| `CBinaryDocumentInfo` | `size` | `m_size` |
| `CBinaryDocumentInfo` | `strings` | `m_strings` |
| `CBinaryPropertyLayout` | `name` | `m_name` |
| `CBinaryPropertyLayout` | `type` | `m_type` |
| `CBinaryTypeLayout` | `children` | `m_children` |
| `CBinaryTypeLayout` | `tag` | `m_tag` |
| `CSectionLayout` | `plan` | `m_plan` |
| `CSectionLayout` | `slots` | `m_slots` |
| `CRecoveryProvenance` | `classes` | `m_classes` |
| `CRecoveryProvenance` | `kind` | `m_kind` |
| `CRecoveryProvenance` | `strings` | `m_strings` |
| `CDocumentConfiguration` | `profile` | `m_profile` |
| `COperation` | `context` | `m_context` |
| `COperation` | `session` | `m_session` |
| `CStreamConfiguration` | `grammar` | `m_grammar` |
| `CStreamConfiguration` | `text_syntax` | `m_textSyntax` |
| `CStreamConfiguration` | `values` | `m_values` |
| `CEntry` | `graph_index` | `m_graphIndex` |
| `CEntry` | `state` | `m_state` |
| `CGraphNode` | `identity` | `m_identity` |
| `CGraphNode` | `object` | `m_pObject` |
| `CPropertySnapshot` | `property` | `m_pProperty` |
| `CPropertySnapshot` | `value` | `m_value` |
| `CMethodBinding` | `implementation` | `m_implementation` |
| `CMethodBinding` | `signature` | `m_pSignature` |
| `CSlot` | `property` | `m_pProperty` |
| `CSlot` | `value` | `m_value` |
| `CCommandResult` | `message` | `m_message` |
| `CChange` | `after` | `m_after` |
| `CChange` | `before` | `m_before` |
| `CChange` | `object` | `m_object` |
| `CChange` | `target` | `m_target` |
| `CApplied` | `index` | `m_index` |
| `CApplied` | `previous` | `m_previous` |
| `CMutationScope` | `flag` | `m_flag` |
| `CField` | `dynamic` | `m_dynamic` |
| `CField` | `inferred` | `m_inferred` |
| `CField` | `name` | `m_name` |
| `CField` | `presentation` | `m_presentation` |
| `CField` | `type` | `m_pType` |
| `CField` | `value` | `m_value` |
| `CComposite` | `control` | `m_control` |
| `CComposite` | `name` | `m_name` |
| `CComposite` | `owner` | `m_pOwner` |
| `CEntry` | `backend` | `m_backend` |
| `CEntry` | `editor` | `m_editor` |
| `CEntry` | `property` | `m_pProperty` |
| `CEntry` | `type` | `m_pType` |
| `CPending` | `file` | `m_file` |
| `CPending` | `name` | `m_name` |
| `CContext` | `field` | `m_field` |
| `CContext` | `objects` | `m_objects` |
| `CContext` | `profiles` | `m_profiles` |
| `CObjectReadEdge` | `kind` | `m_kind` |
| `CObjectWriteEdge` | `kind` | `m_kind` |
| `CObjectWriteEdge` | `object` | `m_pObject` |
| `CTextSyntax` | `separator` | `m_separator` |
| `CFormat` | `generic_reference_scan` | `m_genericReferenceScan` |
| `CFormat` | `human_readable` | `m_humanReadable` |
| `CFormat` | `id` | `m_id` |
| `CFormat` | `label` | `m_label` |
| `CFormat` | `named_enumerations` | `m_namedEnumerations` |
| `CFormat` | `opaque_context_key` | `m_pOpaqueContextKey` |
| `CFormat` | `type` | `m_type` |
| `CFormat` | `write_generic` | `m_pWriteGeneric` |
| `CFieldHeader` | `key` | `m_key` |
| `CFieldLayout` | `header` | `m_header` |
| `CFieldLayout` | `prefix` | `m_prefix` |
| `CGenericData` | `format` | `m_format` |
| `CGenericData` | `layout` | `m_layout` |
| `CGenericData` | `order` | `m_order` |
| `CGenericData` | `properties` | `m_properties` |
| `CGenericData` | `schema` | `m_schema` |
| `CGenericProperty` | `key` | `m_key` |
| `CGenericProperty` | `value` | `m_value` |
| `CGenericValue` | `children` | `m_children` |
| `CGenericValue` | `kind` | `m_kind` |
| `CObjectLayout` | `fields` | `m_fields` |
| `CInlineGraphRecord` | `body` | `m_body` |
| `CInlineGraphRecord` | `reference` | `m_reference` |
| `CInlineGraphReference` | `identity` | `m_identity` |
| `CInlineGraphReference` | `name` | `m_name` |
| `CNamedFieldLayoutCodec` | `begin` | `m_pBegin` |
| `CNamedFieldLayoutCodec` | `end` | `m_pEnd` |
| `CNamedFieldLayoutCodec` | `field` | `m_pField` |
| `CSerializationFieldContext` | `name` | `m_name` |
| `CSerializationFieldContext` | `owner` | `m_pOwner` |
| `CSerializationFieldContext` | `property` | `m_pProperty` |
| `CSerializationFieldContext` | `type` | `m_pType` |
| `CStreamIntegerShape` | `bytes` | `m_bytes` |
| `CPoint2` | `x` | `m_x` |
| `CPoint2` | `y` | `m_y` |
| `CRgba8` | `a` | `m_a` |
| `CRgba8` | `b` | `m_b` |
| `CRgba8` | `g` | `m_g` |
| `CRgba8` | `r` | `m_r` |
| `CGraphOperationPlan` | `identity` | `m_identity` |
| `CSnapshot` | `field` | `m_field` |
| `CSnapshot` | `object` | `m_pObject` |
| `CPopulation` | `base` | `m_pBase` |
| `CPopulation` | `members` | `m_members` |
| `CByteBuffer` | `bytes` | `m_bytes` |
| `CImage` | `format` | `m_format` |
| `CImage` | `height` | `m_height` |
| `CImage` | `width` | `m_width` |
| `CEntry` | `name` | `m_name` |
| `CEntry` | `value` | `m_value` |
| `CSuppressExtraction` | `before` | `m_before` |
| `CTranslationEntry` | `key` | `m_key` |
| `CNode` | `attribute` | `m_attribute` |
| `CNode` | `children` | `m_children` |
| `CNode` | `details` | `m_details` |
| `CNode` | `kind` | `m_kind` |
| `CNode` | `raw_metadata` | `m_rawMetadata` |
| `CNode` | `references` | `m_references` |
| `CMetadataDefinition` | `name` | `m_name` |
| `CMetadataDefinition` | `required` | `m_required` |
| `CMetadataDefinition` | `target` | `m_target` |
| `CMetadataDefinition` | `type` | `m_pType` |
| `CMetadataValue` | `key` | `m_key` |
| `CMetadataValue` | `type` | `m_pType` |
| `CMetadataValue` | `value` | `m_value` |
| `CCompatibilityProfile` | `fields` | `m_fields` |
| `CCompatibilityProfile` | `name` | `m_name` |
| `CSerializedField` | `property` | `m_property` |
| `CSerializedField` | `type` | `m_pType` |
| `CDynamicProperty` | `key` | `m_key` |
| `CDynamicProperty` | `tag` | `m_tag` |
| `CDynamicProperty` | `value` | `m_value` |
| `CDynamicPropertyType` | `tag` | `m_tag` |
| `CDynamicPropertyType` | `type` | `m_pType` |
| `CNamedParameter` | `defaultValue` | `m_defaultValue` |
| `CNamedParameter` | `type` | `m_pType` |
| `CObjectRef` | `object` | `m_pObject` |
| `CObjectRef` | `readOnly` | `m_readOnly` |
| `CParameter` | `defaultValue` | `m_defaultValue` |
| `CParameter` | `passing` | `m_passing` |
| `CParameter` | `type` | `m_pType` |
| `CBitfieldMember` | `name` | `m_name` |
| `CBitfieldMember` | `offset` | `m_offset` |
| `CBitfieldMember` | `type` | `m_pType` |
| `CBitfieldMember` | `width` | `m_width` |
| `CNumericBounds` | `maximum` | `m_maximum` |
| `CNumericBounds` | `minimum` | `m_minimum` |
| `CEntry` | `count` | `m_count` |
| `CEntry` | `load` | `m_load` |
| `CEntry` | `loading` | `m_loading` |
| `CEntry` | `name` | `m_name` |
| `CEntry` | `next` | `m_next` |
| `CEntry` | `object` | `m_pObject` |
| `CEntry` | `previous` | `m_previous` |
| `CLoadingFlag` | `flag` | `m_flag` |
| `CPurgeScope` | `flag` | `m_flag` |
| `CTrial` | `count` | `m_count` |
| `CTrial` | `edges` | `m_edges` |
| `CTrial` | `marked` | `m_marked` |
| `CLoadingScope` | `previous` | `m_pPrevious` |
| `CSetResourceResult` | `error` | `m_error` |
| `CSetResourceResult` | `index` | `m_index` |
| `CSetResourceResult` | `success` | `m_success` |
| `CClassRecord` | `metadata` | `m_metadata` |
| `CClassRecord` | `methods` | `m_methods` |
| `CClassRecord` | `parent` | `m_parent` |
| `CClassRecord` | `properties` | `m_properties` |
| `CMethodRecord` | `callable` | `m_callable` |
| `CMethodRecord` | `method` | `m_method` |
| `CPropertyRecord` | `initial` | `m_initial` |
| `CPropertyRecord` | `metadata` | `m_metadata` |
| `CPropertyRecord` | `type` | `m_type` |
| `CDescription` | `methods` | `m_methods` |
| `CDescription` | `properties` | `m_properties` |
| `CListToken` | `index` | `m_index` |
| `CListToken` | `list` | `m_pList` |
| `CObjectToken` | `id` | `m_id` |
| `CBoundField` | `adapter` | `m_pAdapter` |
| `CBoundField` | `name` | `m_name` |
| `CBoundField` | `property` | `m_pProperty` |
| `CPopulation` | `definitions` | `m_pDefinitions` |
| `CPopulation` | `fields` | `m_fields` |
| `CPopulation` | `members` | `m_members` |
| `CPopulation` | `samples` | `m_samples` |
| `CPopulation` | `unknown` | `m_pUnknown` |
| `CStreamBoundary` | `kind` | `m_kind` |
| `CStreamSectionSpec` | `name` | `m_name` |
| `CStreamStringServices` | `indices` | `m_pIndices` |
| `CStreamStringServices` | `pool` | `m_pPool` |
| `CStreamStringServices` | `sections` | `m_pSections` |
| `CStreamValueConfiguration` | `integers` | `m_pIntegers` |
| `CStreamValueConfiguration` | `strings` | `m_pStrings` |
| `CField` | `key` | `m_key` |
| `CField` | `scanned` | `m_scanned` |
| `CField` | `value` | `m_value` |
| `CPopulation` | `base` | `m_pBase` |
| `CPopulation` | `members` | `m_members` |
| `CRecord` | `fields` | `m_fields` |
| `CRecord` | `known` | `m_pKnown` |
| `CRecord` | `name` | `m_name` |
| `CRecord` | `scanned` | `m_pScanned` |
| `CRecoveredMetadata` | `source` | `m_source` |
| `CRecoveredMetadata` | `status` | `m_status` |
| `CSerializedMetadata` | `bytes` | `m_bytes` |
| `CSerializedMetadata` | `key` | `m_key` |
| `CUnknownClass` | `definitions` | `m_pDefinitions` |
| `CUnknownClass` | `metadata` | `m_metadata` |
| `CUnknownProperty` | `metadata` | `m_metadata` |
| `CUnknownProperty` | `name` | `m_name` |
| `CUnknownPropertySet` | `class_name` | `m_className` |
| `CUnknownPropertySet` | `format` | `m_format` |
| `CUnknownPropertySet` | `properties` | `m_properties` |

## Residual audit and completion work packages

A repeated 20-translation-unit core audit initially reported 345 candidate
violations, down from 1,056 in the same sample at `534dde3` (the reduction
includes the two preceding API/configuration commits). An additional example
and two focused test audits, with the eleven corrected field findings
removed, produce the following deduplicated 582 candidate records in 115
files. These are sampled declaration findings, not unique identifiers, and
include required interoperability names. They are not a complete naming audit.

| Scope | Fields | Methods | Static/global | Local/parameter pointers |
| --- | ---: | ---: | ---: | ---: |
| Public headers | 0 | 74 | 56 | 111 |
| Tests | 103 | 12 | 7 | 40 |
| Examples | 120 | 12 | 14 | 33 |

The separate lexical scan of tracked C++ tests, examples and implementation
files found 416 nonconforming class/struct/union declaration occurrences
and 51 nonconforming literal enumerators (including possible external
declarations). This scan found no such occurrences in ILCPL test sources.
Do not sum these counts as an estimate of all remaining renames: samples
exclude some source files and SDK profiles; macro-generated declarations
and other naming categories require separate inspection. One ALife model
contract translation unit was skipped by the additional symbol audit
because its custom format configuration was not supplied. It did pass the
configured syntax sweep.

Remaining work, in dependency order:

1. Finish member method families, notably compiled binary/stream/document
   operations, format/session string and payload methods, and template
   customization hooks. Keep namespace free functions snake_case and
   standard/SDK overrides unchanged. Update both sides of every `requires`
   probe and validate that optional capabilities remain enabled.
2. Finish constants and storage, notably binary flags, format-policy static
   constants, resource-list traits and mutable loader/purge state. Keep
   standard trait names only where the interoperability contract requires
   them. Audit pointer locals/parameters and all other variable and alias
   rules across core code, optional SDK implementations and tests.
3. Migrate ALife models, demo and test fixtures (including all class
   prefixes, enums, data members and pointers). Preserve registered
   programmatic names and reflected property names; explicit names must
   replace any stringification that would change persisted data.
4. Audit optional SDK configurations, and expand the naming checker from
   its present public-header class/enum scope to the complete policy with
   narrowly documented exemptions. Qualify clang-tidy; do not enable
   blanket auto-fixes.
5. Review handwritten examples and build-contract fixtures; run pinned
   clang-format and regenerate both API references. Run the complete
   regression suites, compatibility and before/after coverage checks, and
   the CI compiler/SDK matrix. Only then rename this document to
   `naming-conventions.md`, remove temporary status material and update
   incoming links.

The formatter, Doxygen, and clang-tidy were not installed in this environment.
The current commit is a development checkpoint, not a CI-qualified release.

## Compiled-document methods and shared constants

The compiled binary, stream and document format methods now use lowerCamelCase
(including strict/permissive template variants). Namespace serialization free
functions retain lower_snake_case. Binary session string/payload methods,
resource mutation guards, editor stream completion, metadata snapshot methods,
script class declarations and the format `writeGeneric` customization and its
capability probe were migrated together. The distinctive binary flag, resource
sentinel, exact-integer and dynamic-section constants now use UPPER_SNAKE_CASE.
Explicit registered strings and integer flag/sentinel values are unchanged.

A fresh GCC 14 CMake build (core, optional LO6RS SDKs disabled) completed all
117 steps for the eight selected targets. All eight CTest entries passed:
configured binary, stream components, stream profiles, editor, catalogs,
unknown framed values, metadata contract, and script class declarations.
The 68 modified C++ source/header files retain their explicit literal
sequences. All eight public naming guard tests and four policy-sync tests
passed, as did both checks. The full build and CI matrix are not qualified.

## Format policies, generated bridges and residual inventory

Format policy identifiers (`ID`, `LABEL`, `HUMAN_READABLE`,
`GENERIC_REFERENCE_SCAN`, etc.), optional tree/graph/sequence and scalar
customization methods, resource-list traits, selected static constants and
thread-local state, and macro-generated bridge helpers now follow the shared
conventions. Each changed capability probe and the corresponding consumer
implementation were migrated together. The `Lo6rsSelf`/`Lo6rsParent` aliases
are PascalCase, and generated bridge factory methods are lowerCamelCase.
Two build-contract diagnostic expectations changed with their C++ symbols;
explicit C++ string literal sequences are unchanged in all 71 affected files.

The fresh GCC build completed 82 steps for 14 selected regression targets.
All 14 passed, as did the diagnostic-parser test and five negative bridge
factory/policy tests. Independent consumer compilation exposed stale field
accesses from the prior aggregate tranche; after correcting those accesses,
both the source-consumer and installed-package contracts passed. The full
parent suite was not rebuilt, and optional SDK profiles remain unqualified.
The two naming guards and their 12 regression tests passed.

### Residual scope (not a new exhaustive compiler audit)

The recovered compiler inventory at `031863d` had 582 sampled candidate
records. Comparing the exact original declaration lines with the current tree
finds 125 renamed spellings (70 methods, 54 static/global declarations in
public headers, and one test static). Every original line could be matched.
Four remaining public method spellings are standard interoperability names:
`CString::c_str` and the three `std::pmr::memory_resource` override names
`do_allocate`, `do_deallocate`, and `do_is_equal`. The two remaining
`RuntimeOverride_required` and `RuntimeOverride_fallback_allowed` constants
are intentional token-pasting aliases for the documented lowercase X-macro
policy tokens; decide whether to retain these as explicit checker exceptions.
Do not replace them independently of the macro contract.

| Scope | Fields | Methods | Static/global | Local/parameter pointers | Open candidates |
| --- | ---: | ---: | ---: | ---: | ---: |
| Public headers | 0 | 0 | 0 | 111 | 111 |
| Tests | 103 | 12 | 6 | 40 | 161 |
| Examples | 120 | 12 | 14 | 33 | 179 |
| Total | 223 | 24 | 20 | 184 | 451 |

The four interop names and two macro-alias review items are excluded from
this open-candidate table. The figures are a line-based comparison of the
old sampled inventory, not proof of exhaustive conformance. Ordinary
variable/parameter case, free functions, type aliases, concepts, template
parameters and macro-generated declarations still require a full semantic
review. The header class/enum guard passes both libraries.

A separate fresh lexical scan of tracked non-public C++ files (tests,
examples, implementation and benchmarks), supplemented by the aligned
`HeapHeader` declaration, found 421 class/struct/union occurrences and 51
literal enumerators requiring review. Two class declarations (`duk_hthread`,
`_win_st`) belong to external C ABIs and must keep their original names.
The other 419 type declarations require migration or explicit review.
This scan is not a C++ parser and can miss macros, complex declarations
and template instantiations. ILCPL non-public source had no findings in
this scan; its complete semantic qualification remains separate.

| Scope | Class/struct/union candidates | Enumerator candidates |
| --- | ---: | ---: |
| Tests | 344 | 31 |
| Examples | 56 | 13 |
| Implementation | 17 (including two ABI declarations) | 7 |
| Benchmarks | 4 | 0 |

### Closure order

1. Resolve all sampled core pointer locals and parameters and finish the
   semantic audit of the public headers, including uninstantiated hooks.
2. Migrate adapter implementation names, preserving the SDK ABI and the
   JavaScript/Lua-facing names. Run actual SDK-specific configurations.
3. Migrate ALife, benchmarks and tests by fixture/module, introducing
   explicit reflected class/property/method names wherever a C++ rename
   would otherwise change stringification. Test persisted fixtures against
   the pre-migration wire contract rather than changing expected output to
   match a renamed native symbol.
4. Run full semantic naming checks in both projects, review narrow
   interoperability exceptions, qualify clang-tidy and make its checks
   mandatory only when the real diagnostics are resolved. Audit free
   functions, alias/namespace/macro rules and uncovered sources.
5. Finish handwritten documentation and build fixtures; run the pinned
   formatter and regenerate both Doxygen API references. Run complete
   LO6RS/ILCPL suites, coverage comparison and remote compiler/SDK matrix.
   Then rename this temporary document to `naming-conventions.md` and
   update all links. Do not claim completion before the gates pass.

The pinned clang-format 23.1.1, Doxygen 1.18.0 and clang-tidy are unavailable
locally. The formatter hook was bypassed; CI requirements were not weakened.

## Non-public class and enumeration tranche

The non-public audit at `20abf8b` contained 419 project-owned class/struct/union
declaration findings and 51 enumerator findings (two external C ABI declarations
are exempt). The migration changed the C++ types while retaining original
programmatic names at 211 `LO6RS_BEGIN_CLASS_NAMED` registrations. Enum label
macros with renamed enumerators use explicit labels. `Object` and `Node` fixtures
use `CTestObject` and `CTestNode` to avoid collisions with library-owned types.
The remaining type spellings are listed below; the table describes C++ symbols,
not changes to saved-world or script identities.

| Former native type | Current native type |
| --- | --- |
| `A` | `CA` |
| `Abstract` | `CAbstract` |
| `Actor` | `CActor` |
| `Additional` | `CAdditional` |
| `AllowedTag` | `CAllowedTag` |
| `Alternate` | `CAlternate` |
| `AlternateString` | `CAlternateString` |
| `AlternateStringCandidate` | `CAlternateStringCandidate` |
| `ArchiveAliasProbe` | `CArchiveAliasProbe` |
| `ArchiveOnly` | `CArchiveOnly` |
| `AssetHeaderBinary` | `CAssetHeaderBinary` |
| `AssetTag` | `CAssetTag` |
| `B` | `CB` |
| `Base` | `CBase` |
| `Baseline` | `CBaseline` |
| `Behavior` | `CBehavior` |
| `BehaviorDefinition` | `CBehaviorDefinition` |
| `BehaviorHost` | `CBehaviorHost` |
| `BenchTag` | `CBenchTag` |
| `BigEndian32` | `CBigEndian32` |
| `Bookmark` | `CBookmark` |
| `Branch` | `CBranch` |
| `Bridge` | `CBridge` |
| `Broken` | `CBroken` |
| `Buffer` | `CBuffer` |
| `Callback` | `CCallback` |
| `Case` | `CCase` |
| `CatalogTag` | `CCatalogTag` |
| `CellPosition` | `CCellPosition` |
| `Character` | `CCharacter` |
| `Child` | `CChild` |
| `Combined` | `CCombined` |
| `ConsumerChild` | `CConsumerChild` |
| `ConsumerObject` | `CConsumerObject` |
| `ConsumerParent` | `CConsumerParent` |
| `ConsumerTree` | `CConsumerTree` |
| `ContextNode` | `CContextNode` |
| `ContextualCount` | `CContextualCount` |
| `ContextualSequence` | `CContextualSequence` |
| `ContextualText` | `CContextualText` |
| `Controlled` | `CControlled` |
| `CooperativeCreature` | `CCooperativeCreature` |
| `CopyCounted` | `CCopyCounted` |
| `CopyOnly` | `CCopyOnly` |
| `CountedValue` | `CCountedValue` |
| `CountingEnvelope` | `CCountingEnvelope` |
| `Creature` | `CCreature` |
| `Custom` | `CCustom` |
| `CustomCopyDescriptor` | `CCustomCopyDescriptor` |
| `CustomTreeBody` | `CCustomTreeBody` |
| `Cycle` | `CCycle` |
| `CycleTag` | `CCycleTag` |
| `DefaultGuard` | `CDefaultGuard` |
| `Derived` | `CDerived` |
| `DerivedItem` | `CDerivedItem` |
| `DictionaryGraph` | `CDictionaryGraph` |
| `DictionaryState` | `CDictionaryState` |
| `EcologicalCreature` | `CEcologicalCreature` |
| `EditedActor` | `CEditedActor` |
| `EmbeddedAlias` | `CEmbeddedAlias` |
| `EmbeddedRoot` | `CEmbeddedRoot` |
| `EmptySection` | `CEmptySection` |
| `EmptySectionState` | `CEmptySectionState` |
| `End` | `CEnd` |
| `Entity` | `CEntity` |
| `Envelope` | `CEnvelope` |
| `EvolutionExperiment` | `CEvolutionExperiment` |
| `EvolvingTrailCreature` | `CEvolvingTrailCreature` |
| `Expected` | `CExpected` |
| `ExtraDictionary` | `CExtraDictionary` |
| `ExtraDictionaryCodec` | `CExtraDictionaryCodec` |
| `ExtraDictionaryState` | `CExtraDictionaryState` |
| `FailedStringWriter` | `CFailedStringWriter` |
| `FailingCandidate` | `CFailingCandidate` |
| `FailingResource` | `CFailingResource` |
| `FertilityZone` | `CFertilityZone` |
| `FieldRecord` | `CFieldRecord` |
| `Fields` | `CFields` |
| `Final` | `CFinal` |
| `First` | `CFirst` |
| `Fixture` | `CFixture` |
| `Food` | `CFood` |
| `ForeignTag` | `CForeignTag` |
| `FormatSample` | `CFormatSample` |
| `FounderBroodGame` | `CFounderBroodGame` |
| `Fragile` | `CFragile` |
| `FragileNode` | `CFragileNode` |
| `FrameInfo` | `CFrameInfo` |
| `Framed` | `CFramed` |
| `FramedCompleteOnly` | `CFramedCompleteOnly` |
| `FramedOpaqueOnly` | `CFramedOpaqueOnly` |
| `Future` | `CFuture` |
| `FuzzNode` | `CFuzzNode` |
| `FuzzRoot` | `CFuzzRoot` |
| `Game` | `CGame` |
| `GeneticCreature` | `CGeneticCreature` |
| `Genome` | `CGenome` |
| `Grid` | `CGrid` |
| `Hazard` | `CHazard` |
| `HeaderRecord` | `CHeaderRecord` |
| `HeapHeader` | `CHeapHeader` |
| `Hero` | `CHero` |
| `Holder` | `CHolder` |
| `Host` | `CHost` |
| `HostCallables` | `CHostCallables` |
| `IdentifiedTree` | `CIdentifiedTree` |
| `ImageTag` | `CImageTag` |
| `ImpliedClass` | `CImpliedClass` |
| `Incomplete` | `CIncomplete` |
| `InheritedOnly` | `CInheritedOnly` |
| `Inline` | `CInline` |
| `InlinePreflight` | `CInlinePreflight` |
| `InvalidEnvelope` | `CInvalidEnvelope` |
| `InvalidLayout` | `CInvalidLayout` |
| `Item` | `CItem` |
| `JavaScriptBridge` | `CJavaScriptBridge` |
| `KnownBehavior` | `CKnownBehavior` |
| `KnownRecovery` | `CKnownRecovery` |
| `LanguageSelection` | `CLanguageSelection` |
| `LateAllocation` | `CLateAllocation` |
| `Leaf` | `CLeaf` |
| `LeafTag` | `CLeafTag` |
| `Level` | `CLevel` |
| `LevelAsset` | `CLevelAsset` |
| `LevelSettings` | `CLevelSettings` |
| `LevelTag` | `CLevelTag` |
| `Lifetime` | `CLifetime` |
| `LimitedString` | `CLimitedString` |
| `ListBox` | `CListBox` |
| `LivingTag` | `CLivingTag` |
| `LivingType` | `CLivingType` |
| `Logged` | `CLogged` |
| `LongNamedNode` | `CLongNamedNode` |
| `Marker` | `CMarker` |
| `MemoryFilesystem` | `CMemoryFilesystem` |
| `Menu` | `CMenu` |
| `Mid` | `CMid` |
| `MidTag` | `CMidTag` |
| `Missing` | `CMissing` |
| `MissingContinuation` | `CMissingContinuation` |
| `MixedWorld` | `CMixedWorld` |
| `Model` | `CModel` |
| `ModelTag` | `CModelTag` |
| `ModelsTag` | `CModelsTag` |
| `MoveBackend` | `CMoveBackend` |
| `NarrowActor` | `CNarrowActor` |
| `NarrowRoot` | `CNarrowRoot` |
| `Native` | `CNative` |
| `NativeDecision` | `CNativeDecision` |
| `NativeOnly` | `CNativeOnly` |
| `Nested` | `CNested` |
| `NetworkHeader` | `CNetworkHeader` |
| `NoDefault` | `CNoDefault` |
| `Node` | `CTestNode` |
| `NonOwningFirst` | `CNonOwningFirst` |
| `NoninteractiveStartup` | `CNoninteractiveStartup` |
| `Nonseekable` | `CNonseekable` |
| `NonseekableInput` | `CNonseekableInput` |
| `NulStrings` | `CNulStrings` |
| `Object` | `CTestObject` |
| `ObjectBox` | `CObjectBox` |
| `ObservedComponent` | `CObservedComponent` |
| `ObservedValueType` | `CObservedValueType` |
| `OperationNode` | `COperationNode` |
| `OrdinaryThrowing` | `COrdinaryThrowing` |
| `Other` | `COther` |
| `OtherProfile` | `COtherProfile` |
| `OtherReadable` | `COtherReadable` |
| `OtherTag` | `COtherTag` |
| `OwnedValues` | `COwnedValues` |
| `Owner` | `COwner` |
| `OwnerTag` | `COwnerTag` |
| `ParameterizedGraph` | `CParameterizedGraph` |
| `ParameterizedTree` | `CParameterizedTree` |
| `Parent` | `CParent` |
| `Payload` | `CPayload` |
| `Picture` | `CPicture` |
| `Plain` | `CPlain` |
| `PmrSequence` | `CPmrSequence` |
| `Point` | `CPoint` |
| `PointType` | `CPointType` |
| `Position` | `CPosition` |
| `PreflightNode` | `CPreflightNode` |
| `ProfileNode` | `CProfileNode` |
| `Prompt` | `CPrompt` |
| `Realm` | `CRealm` |
| `RecoveryBase` | `CRecoveryBase` |
| `Register` | `CRegister` |
| `RegisterFormats` | `CRegisterFormats` |
| `Registration` | `CRegistration` |
| `ReportAllocations` | `CReportAllocations` |
| `ReproductiveCreature` | `CReproductiveCreature` |
| `ReproductiveGame` | `CReproductiveGame` |
| `Reset` | `CReset` |
| `ResourceNode` | `CResourceNode` |
| `Retained` | `CRetained` |
| `Reverse` | `CReverse` |
| `ReversedQuoted` | `CReversedQuoted` |
| `RollbackNode` | `CRollbackNode` |
| `Root` | `CRoot` |
| `RootTag` | `CRootTag` |
| `RuntimeDecision` | `CRuntimeDecision` |
| `RuntimeScriptHost` | `CRuntimeScriptHost` |
| `Sample` | `CSample` |
| `Scene` | `CScene` |
| `Scope` | `CScope` |
| `ScriptDecision` | `CScriptDecision` |
| `ScriptSpeciesHost` | `CScriptSpeciesHost` |
| `Second` | `CSecond` |
| `SectionNode` | `CSectionNode` |
| `SectionedGraph` | `CSectionedGraph` |
| `SequenceInfo` | `CSequenceInfo` |
| `Shape` | `CShape` |
| `ShortHeader` | `CShortHeader` |
| `Sink` | `CSink` |
| `Sized` | `CSized` |
| `SoundTag` | `CSoundTag` |
| `Special` | `CSpecial` |
| `SpecializedString` | `CSpecializedString` |
| `SpecializedTree` | `CSpecializedTree` |
| `Spring` | `CSpring` |
| `StackRestore` | `CStackRestore` |
| `StagedFramed` | `CStagedFramed` |
| `State` | `CState` |
| `Sword` | `CSword` |
| `Tag` | `CTag` |
| `TagType` | `CTagType` |
| `TerminatedStrings` | `CTerminatedStrings` |
| `Terrain` | `CTerrain` |
| `TerrainPreview` | `CTerrainPreview` |
| `TerrainSpec` | `CTerrainSpec` |
| `TestBackend` | `CTestBackend` |
| `TestDirectory` | `CTestDirectory` |
| `TestEngine` | `CTestEngine` |
| `TestFrame` | `CTestFrame` |
| `TextObject` | `CTextObject` |
| `TextureTag` | `CTextureTag` |
| `ThrowingOrder` | `CThrowingOrder` |
| `Throws` | `CThrows` |
| `TopTag` | `CTopTag` |
| `TrailGame` | `CTrailGame` |
| `TraversalNode` | `CTraversalNode` |
| `TreeRoot` | `CTreeRoot` |
| `UnboundedIndex` | `CUnboundedIndex` |
| `UnboundedString` | `CUnboundedString` |
| `Unchecked` | `CUnchecked` |
| `UnknownBehavior` | `CUnknownBehavior` |
| `UnknownBranch` | `CUnknownBranch` |
| `UnknownLeaf` | `CUnknownLeaf` |
| `Unsupported` | `CUnsupported` |
| `Values` | `CValues` |
| `Wall` | `CWall` |
| `WallTag` | `CWallTag` |
| `WallType` | `CWallType` |
| `Weapon` | `CWeapon` |
| `WeightedNode` | `CWeightedNode` |
| `World` | `CWorld` |
| `Wrong` | `CWrong` |
| `WrongBridge` | `CWrongBridge` |
| `WrongRuntimeBridge` | `CWrongRuntimeBridge` |

Ten rebuilt Clang core, graph, static enum, generated bridge, contextual sequence
and ALife contract tests passed. The broader build revealed three stale generated
header-isolation tests referring to `serialization::ObjectGraph`; their CMake
source now uses `serialization::CObjectGraph`. Full matrix qualification is still
required.

## Core pointer names and explicit reflection macros

The previous sampled public-header pointer inventory contained 111 candidates.
Compiler-resolved references migrated 104 declarations in 37 files; the seven
remaining lambda, function-pointer and generated-macro entries were addressed
by scope-specific changes. The metadata snapshot uses `pParent` for the nested
parent lookup to avoid a shadowing collision. The implicit registration builder
is now `pBuilder`; explicit uses in extension blocks were migrated. This is a
sampled inventory, not an exhaustive assertion about all pointer declarations.

Explicit named property, presented property, metadata, managed resource and
unknown-object registration macros preserve persistent names independently of
native spellings. Existing shorthand macros remain compatible. The pointer
fixture `CActor::m_pWeapon` / `CWeapon::m_pOwner` exercises explicit old field
keys. The 25 generated placeholder types and five additional aligned fixture
types were migrated. The mandatory lexical naming check now examines both
libraries' public headers and present source/test/example/benchmark trees,
recognizes `alignas`, and checks explicit unknown-object generation calls.
Ten naming-guard tests, four policy-sync tests, and twelve targeted Clang
regressions passed. Full final-tree qualification and other identifier
categories remain outstanding.

## Sampled test-fixture instance members

The compiler-derived fixture pass migrated 84 selected member declarations
(514 resolved declaration/reference edits), with 59 explicit persistent-property
registrations. The legacy resource setter callback fields whose names participate
in token pasting were retained for individual review. Three additional metadata
consumer field accesses were corrected. All 19 sampled fixture translation units
passed Clang syntax checks, and all 21 rebuilt regression entries, including
metadata and filesystem consumers, passed. This is not an exhaustive fixture
member inventory.

## Sampled ALife model and simulation members

The ALife instance-member pass migrated 107 declarations across 59 C++ files,
with 2,213 compiler-resolved edits and 34 additional reviewed dependent access
sites. Ninety-three reflection registrations now explicitly retain the original
persistent property names. A lexical comparison retained all existing literal
sequences and added 93 explicit names. All 45 configured ALife translation-unit
syntax checks passed after corrections, and the application, model contract and
simulation contract compiled and linked. All 15 selected ALife CTest entries
passed. The Node implementation passed a separate strict Clang syntax check
against the installed SDK, not a runtime integration test.

The complete configured core-only Clang build and CTest suite at the earlier
type-name checkpoint `adc9c82` passed with 267 passing entries and 12 skipped
optional-integration entries (279 total). Subsequent commits have targeted
regression qualification, not a repeated full final-tree run. The current
lexical type checker and policy synchronization tests pass (10 and 4 tests).

Comparison against the earlier 451-candidate inventory matches 296 migrated
declarations (111 core pointers, 84 fixture members, and 101 example members).
The remaining 155 entries require review: 38 fields (including two uncertain
owner matches), 24 methods, 20 static/global names, and 73 local/parameter
pointers. This comparison is not a fresh exhaustive semantic inventory. The
complete naming audit, pinned formatting and generated documentation, optional
SDK qualification, coverage comparison and remote matrix remain outstanding.

## Revised type markers: core local and Boolean data names

The shared policy now specifies `_ptr` and `_bool` for snake_case local
variables and parameters, with `p` and `b` following `m_`, `sm_` or `g_`
for pointer and Boolean data members and globals. Named constants and
enumerators do not acquire type markers; functions and methods never use
Hungarian notation. No string marker or compound marker is introduced.

The first compiler-assisted LO6RS pass sampled 15 translation units using
the configured Clang compilation database. It applied 424 pointer and 92
Boolean local/parameter declaration renames with collision and reference
checks, plus 58 Boolean member/global declarations. The scope-limited pass
left 110 candidate locals for individual review and deferred the ambiguous
`m_before` member spelling shared with non-Boolean storage. Existing explicit
string literals were unchanged across all 154 affected C++ files. The
reflected Boolean fixture retains its persistent `flag` property name.
All 16 rebuilt regression entries passed. The full final-tree matrix and
coverage qualification are still outstanding.

| Previous Boolean member/global | Current |
| --- | --- |
| `g_activePurge` | `g_bActivePurge` |
| `g_suppressCollection` | `g_bSuppressCollection` |
| `m_applying` | `m_bApplying` |
| `m_capturedOpaque` | `m_bCapturedOpaque` |
| `m_deferUnknownPopulation` | `m_bDeferUnknownPopulation` |
| `m_discovered` | `m_bDiscovered` |
| `m_dynamic` | `m_bDynamic` |
| `m_fail` | `m_bFail` |
| `m_flag` | `m_bFlag` |
| `m_genericEdits` | `m_bGenericEdits` |
| `m_genericReferenceScan` | `m_bGenericReferenceScan` |
| `m_graphIdentityContext` | `m_bGraphIdentityContext` |
| `m_grouping` | `m_bGrouping` |
| `m_hinted` | `m_bHinted` |
| `m_humanReadable` | `m_bHumanReadable` |
| `m_inferred` | `m_bInferred` |
| `m_isConst` | `m_bIsConst` |
| `m_keepOpen` | `m_bKeepOpen` |
| `m_legacyResourceNameDomain` | `m_bLegacyResourceNameDomain` |
| `m_legacyResourceNames` | `m_bLegacyResourceNames` |
| `m_loading` | `m_bLoading` |
| `m_marked` | `m_bMarked` |
| `m_namedEnumerations` | `m_bNamedEnumerations` |
| `m_needsPool` | `m_bNeedsPool` |
| `m_negative` | `m_bNegative` |
| `m_nullable` | `m_bNullable` |
| `m_opaqueCompatible` | `m_bOpaqueCompatible` |
| `m_probe` | `m_bProbe` |
| `m_promoteUnknownProperties` | `m_bPromoteUnknownProperties` |
| `m_published` | `m_bPublished` |
| `m_purging` | `m_bPurging` |
| `m_queued` | `m_bQueued` |
| `m_readOnly` | `m_bReadOnly` |
| `m_reading` | `m_bReading` |
| `m_recover` | `m_bRecover` |
| `m_recoveryOnly` | `m_bRecoveryOnly` |
| `m_reject` | `m_bReject` |
| `m_requireOriginalGraphForOpaque` | `m_bRequireOriginalGraphForOpaque` |
| `m_required` | `m_bRequired` |
| `m_runtime` | `m_bRuntime` |
| `m_runtimeExtensible` | `m_bRuntimeExtensible` |
| `m_runtimeImplementationRequired` | `m_bRuntimeImplementationRequired` |
| `m_scanned` | `m_bScanned` |
| `m_sealed` | `m_bSealed` |
| `m_success` | `m_bSuccess` |
| `m_unresolvedClass` | `m_bUnresolvedClass` |
| `m_unresolvedClasses` | `m_bUnresolvedClasses` |

The follow-up examined all remaining legacy `pCamelCase` tokens in tracked
LO6RS C++ sources: 45 distinct spellings and 529 occurrences. The macro-local
`pBuilder` exposed by advanced registration blocks is now `builder_ptr`;
consumer examples and handwritten documentation use the revised name. No
explicit serialized names were changed. The final lexical scan found no
remaining legacy `pCamelCase` tokens outside comments/literals in either
library's tracked C++ code. All 26 rebuilt LO6RS tests passed, including
configured binary, stream components, generated bridges and graph rollback.
Node and Duktape (existing Debian ABI mode) syntax checks passed.

The optional adapter audit also exposed pre-existing `CCommandResult::message`
and `CField::name` references. The three editor backends now refer to
`m_message` and `m_name`; ImGui's open-state member and the Qt/ImGui Boolean
temporaries follow the new marker policy. The ncurses syntax check passed using
the existing Debian ABI mode. Qt and ImGui SDKs are not available locally;
their corresponding changes need qualification on the full SDK CI profile.

### Fixture and example follow-up

A fresh 33-translation-unit sample identified 180 candidate pointer/Boolean
names under the revised policy (including newly sampled examples and fixtures).
The follow-up migrated 41 pointer locals/parameters, 34 Boolean locals/parameters,
three ALife Boolean members, one layout-test Boolean member, the mutable
runtime test Boolean static member, and ALife's borrowed behavior-host global.
The explicit `predator` and `destructible` property keys are preserved.
Both ALife contracts and the application and demonstration targets compiled;
27 of 35 selected regression entries passed and eight optional-engine tests
were skipped, with no failures. A repeated scan of the same translation units
found 98 remaining candidates (63 pointer locals/parameters, 28 Boolean
locals/parameters, four pointer fields and three Boolean fields). These are
sampled candidates, not an exhaustive conformance result. The complete
final-tree matrix, pinned formatting and generated references remain pending.

Both independent LO6RS source-consumer and installed-package contracts passed
on the final source tree. The repository-wide naming guard and policy-sync
checks also passed, including all fifteen regression tests for those checks.

### Residual marker cleanup

Reviewed and migrated the 98 entries from the preceding sampled marker
inventory, including command-local pointers, lambda captures, Boolean test
macro locals, and the remaining runtime marker fields. The demo and scene
editor native model members also follow the scope and marker conventions;
explicit named registration retains the original property keys. The fresh
compiler-derived audit of the 27 affected source translation units completed
without parse errors. No runtime pointer/Boolean name candidates remained in
that sample; fourteen local compile-time Boolean constants and other naming
categories still required review. This sample is not an exhaustive source or
SDK inventory.

All 33 rebuilt Clang regression entries passed, including the demo and scene
acceptance tests, ALife acceptance, reflection, editor transactions, graph,
formats, metadata and static enums. All fifteen naming-guard and policy-sync
regression tests passed. Pinned formatting and generated API references
remain unqualified locally.

### Wider naming cleanup and compiler audit

The next tranche migrated the remaining sampled ALife methods and constants,
resource trait aliases (`Dependencies`, `TagType`, `PayloadType`, `IndexType`),
reflection aliases, enum-label members, compile-time format probes, demo model
fields and reflected test methods. Explicit class, property and method
registration names retain the previous persistent and script-facing keys.
The catalog example's `example::CCharacter` name was already used before the
naming migration; retain it explicitly.

Managed resource assignment formerly derived its optional callback name by
pasting the native member token. The new explicit callback registration and
setter forms decouple native member and method spelling from the persistent
property name and require the callback to be callable. The original optional
callback form remains supported and is exercised by its compatibility fixture.
The missing-callback negative compilation contract and the existing resource
callback rejection/retention tests passed.

The 46 selected Clang regression and consumer-contract entries passed with no
failures or skips, including ALife, demo/scene round trips, configured binary,
reflection, editor transactions, resource properties and the independent
source and installed-package consumers. Node, Duktape and ncurses passed
strict syntax checks (Duktape and ncurses used their Debian ABI declarations).
Qt, ImGui and other absent SDK configurations are not qualified by this run.

The new optional read-only libclang auditor consumes a CMake compilation
database and checks canonical pointer and Boolean types, scopes, constants,
methods/free functions, namespaces and aliases. It reports parse failures
explicitly. Pure rule tests run in CI; its live compiler integration test
passed locally. A broader audit selected 46 distinct compile commands; all
parsed successfully. The raw inventory contained 176 candidates, four of
which were constructor templates misclassified as methods. The auditor now
recognizes this case (covered by the live regression), leaving a filtered
inventory of 172 candidates: 106 in tests, 37 in library headers, 26 in
examples and three in benchmarks. These include standard-required names,
legacy callback compatibility and macro aliases that need individual review.
Because the sample and audit rules were widened, this is not directly
comparable with the preceding 98-entry inventory. This is not a complete
repository conformance result; optional adapters and additional build profiles,
handwritten documentation, the original wire-name baseline, the full final
regression suite and coverage comparison, pinned formatting and generated
API documentation still require qualification.

### Residual inventory and optional integration review

All 172 entries in the preceding sampled inventory were individually reviewed:
157 actionable declarations were migrated using compiler-resolved references
and targeted dependent/macro reference updates. Fifteen standard-library,
compatibility and token-pasting names were retained as exact reviewed
exceptions. The existing persistent property names were made explicit where
native member identifiers changed. The auditor now recognizes translation-unit
scope and multiline constant declarations; `--include-exceptions` lists
otherwise suppressed reviewed exceptions. Nine auditor regression tests pass,
including the live compiler integration tests for those fixes.

The complete configured core Clang build succeeded. A wider read-only audit
examined 298 distinct compile commands: 275 parsed successfully, while 23
were intentional negative compilation configurations. The deduplicated raw
inventory contains 1,160 candidates (823 in tests, 317 in examples, ten in
LO6RS public headers, nine in implementation headers and one in ILCPL). It
was collected before the subsequent optional-integration and virtual-filesystem
cleanup, using the earlier constant-classification rule for part of the run;
it is a work inventory rather than a final conformance measurement. Most of
these findings were outside the preceding 46-command sample. A further
source-wide review of test and example names is still required, with special
attention to reflected property keys and macro-derived callbacks.

The full configured core CTest run completed with 268 passes, twelve expected
optional-integration skips and no failures (280 entries). This verifies the
core migration checkpoint before the optional-adapter delta.

The Node, Duktape and ncurses audit identified 180 candidates. Of those,
172 were migrated and eight exact Duktape ABI aliases retained. A repeat of
those three adapter compile commands reports zero candidates and no incomplete
parses. The SDK-enabled demo and both Node/Duktape ALife consumer source
configurations pass syntax checks. The virtual filesystem API family was
migrated together with its PhysicsFS override and consumer fixture. The
allocator-provider macro and ILCPL local type-name constant were also fixed.
Eight rebuilt tests pass in the SDK-enabled checkout: Node, Duktape, JavaScript
bridge, both ncurses terminal contracts, virtual filesystem, and both ILCPL
type-name configurations (including no exceptions/no RTTI). The subsequent
virtual-filesystem loop-variable correction passed its rebuilt regression.

Lua, Qt and PhysicsFS source corrections were reviewed but cannot be compiled
against their actual SDKs in this environment. ImGui also remains unqualified.
The full core suite was not repeated after these adapter and two core-header
corrections. The existing explicit C++ string literals were retained across
98 changed C++ files, with 41 additional explicit persistent-name literals.
Pinned formatting, generated Doxygen references, the final coverage comparison
and cross-platform GitHub Actions qualification remain outstanding. The
migration document is not finalized while the expanded test/example inventory
and these checks remain outstanding.
