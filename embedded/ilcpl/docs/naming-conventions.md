# C++ naming conventions and compatibility mappings

The [shared coding standard](coding-style.md) is normative; see also the [LO6RS conventions](../../../docs/development/naming-conventions.md).
Use C-prefixed class, struct and union names, PascalCase scoped enum types,
UPPER_SNAKE_CASE enumerators and named constants, lowerCamelCase methods,
and lower_snake_case free functions, ordinary locals and parameters.
Runtime pointer and Boolean locals/parameters use `_ptr` and `_bool`.
Members and mutable globals use `m_`, `sm_` or `g_`, followed by the
appropriate `p` or `b` marker for pointers or Booleans; do not combine markers.
Omit pointer/Boolean prefixes and suffixes for variable bases with fewer than
four letters (count letters only); keep member/global scope prefixes.
No Hungarian marker is required on a function name. See the shared policy for
standard-library and SDK interoperability exceptions.

Native spelling changes must not alter wire, reflection, resource or scripting
identities. Use explicit named registrations and explicit owner callbacks
where native spelling would otherwise determine an external name.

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

## Identifier mappings

| Previous | Current |
| --- | --- |
| `Access` | `CAccess` |
| `Ambiguous` | `CAmbiguous` |
| `Argument` | `CArgument` |
| `ArgumentMatch` | `CArgumentMatch` |
| `ArgumentScore` | `CArgumentScore` |
| `Base` | `CBase` |
| `BaseConversion` | `CBaseConversion` |
| `Binding` | `CBinding` |
| `CallableDirectory` | `CCallableDirectory` |
| `CallableHandle` | `CCallableHandle` |
| `Callback` | `CCallback` |
| `CandidateRejection` | `CCandidateRejection` |
| `CellAccess` | `CCellAccess` |
| `Constructed` | `CConstructed` |
| `ConstructorBinding` | `CConstructorBinding` |
| `ConstructorCandidate` | `CConstructorCandidate` |
| `Consumer` | `CConsumer` |
| `Container` | `CContainer` |
| `ConversionPolicy` | `CConversionPolicy` |
| `ConversionResult` | `CConversionResult` |
| `Counter` | `CCounter` |
| `Creature` | `CCreature` |
| `Derived` | `CDerived` |
| `DistinctCategoryBinding` | `CDistinctCategoryBinding` |
| `Enemy` | `CEnemy` |
| `Entry` | `CEntry` |
| `EnumDescriptor` | `CEnumDescriptor` |
| `EnumMember` | `CEnumMember` |
| `EnumTraits` | `CEnumTraits` |
| `EnumerationValue` | `CEnumerationValue` |
| `Environment` | `CEnvironment` |
| `Execution` | `CExecution` |
| `Factory` | `CFactory` |
| `FreeFunctionBinding` | `CFreeFunctionBinding` |
| `FunctionBinding` | `CFunctionBinding` |
| `FundamentalName` | `CFundamentalName` |
| `Further` | `CFurther` |
| `Gauge` | `CGauge` |
| `GaugeBase` | `CGaugeBase` |
| `GaugePrefix` | `CGaugePrefix` |
| `InvocationResult` | `CInvocationResult` |
| `Item` | `CItem` |
| `Left` | `CLeft` |
| `Math` | `CMath` |
| `MethodBinding` | `CMethodBinding` |
| `MethodCandidate` | `CMethodCandidate` |
| `MethodTraits` | `CMethodTraits` |
| `Name` | `CName` |
| `NamedMethod` | `CNamedMethod` |
| `NamedProperty` | `CNamedProperty` |
| `NativeCallResult` | `CNativeCallResult` |
| `NativeCallStatus` | `CNativeCallStatus` |
| `Null` | `CNull` |
| `Number` | `CNumber` |
| `NumericCapabilities` | `CNumericCapabilities` |
| `NumericPreference` | `CNumericPreference` |
| `ObjectHandle` | `CObjectHandle` |
| `ObjectRegistry` | `CObjectRegistry` |
| `OverloadCallResult` | `COverloadCallResult` |
| `OverloadCandidate` | `COverloadCandidate` |
| `OverloadResolution` | `COverloadResolution` |
| `Point` | `CPoint` |
| `Prefix` | `CPrefix` |
| `PrivateDerived` | `CPrivateDerived` |
| `Proxy` | `CProxy` |
| `ProxyCache` | `CProxyCache` |
| `Qualifiers` | `CQualifiers` |
| `Right` | `CRight` |
| `Root` | `CRoot` |
| `Scope` | `CScope` |
| `ScriptFunction` | `CScriptFunction` |
| `SharedBase` | `CSharedBase` |
| `SharedConsumer` | `CSharedConsumer` |
| `SharedDerived` | `CSharedDerived` |
| `SharedPrefix` | `CSharedPrefix` |
| `SharedReturn` | `CSharedReturn` |
| `SharedState` | `CSharedState` |
| `Signature` | `CSignature` |
| `SingleCategoryBinding` | `CSingleCategoryBinding` |
| `Target` | `CTarget` |
| `TargetModel` | `CTargetModel` |
| `Tracked` | `CTracked` |
| `TypeNames` | `CTypeNames` |
| `UniqueReturn` | `CUniqueReturn` |
| `Value` | `CValue` |
| `ViableCandidate` | `CViableCandidate` |
| `VirtualDerived` | `CVirtualDerived` |
| `api_failure` | `apiFailure` |
| `as_const` | `asConst` |
| `assess_` | `m_pAssess` |
| `assess_argument` | `assessArgument` |
| `assess_receiver` | `assessReceiver` |
| `assessor_` | `m_pAssessor` |
| `bases_` | `m_pBases` |
| `callable_` | `m_callable` |
| `canonical_name` | `canonicalName` |
| `capture_named` | `captureNamed` |
| `catalog_` | `m_catalog` |
| `cell_access` | `cellAccess` |
| `collecting_` | `m_collecting` |
| `constructors_` | `m_constructors` |
| `depth_` | `m_depth` |
| `directory_` | `m_directory` |
| `entries_` | `m_entries` |
| `entry_` | `m_pEntry` |
| `environment_` | `m_pEnvironment` |
| `expose_class` | `exposeClass` |
| `expose_numeric_cast` | `exposeNumericCast` |
| `expose_reference_cell` | `exposeReferenceCell` |
| `expose_shared_state` | `exposeSharedState` |
| `find_cell` | `findCell` |
| `find_method` | `findMethod` |
| `find_property` | `findProperty` |
| `find_registered` | `findRegistered` |
| `get_compatible` | `getCompatible` |
| `get_shared` | `getShared` |
| `id_` | `m_id` |
| `invoke_` | `m_pInvoke` |
| `invoker_` | `m_pInvoker` |
| `is_const` | `isConst` |
| `members_` | `m_members` |
| `methods_` | `m_methods` |
| `mutable_method` | `mutableMethod` |
| `name_` | `m_name` |
| `names_` | `m_names` |
| `parameters_` | `m_parameters` |
| `policy_` | `m_policy` |
| `properties_` | `m_properties` |
| `read_object` | `readObject` |
| `read_string` | `readString` |
| `read_wrapped_callable` | `readWrappedCallable` |
| `readonly_` | `m_readonly` |
| `receiver_` | `m_pReceiver` |
| `receiver_assessor_` | `m_pReceiverAssessor` |
| `receiver_type` | `receiverType` |
| `register_base` | `registerBase` |
| `register_types` | `registerTypes` |
| `registry_` | `m_registry` |
| `resource_` | `m_pResource` |
| `signature_` | `m_pSignature` |
| `take_unique` | `takeUnique` |
| `target_` | `m_pTarget` |
| `type_` | `m_type` |
| `valid_method` | `validMethod` |
| `valid_name` | `validName` |

Scoped enumerators now use uppercase snake case; explicit registered names remain unchanged.

## Member and aggregate field mappings

Compiler-aware renames were supplemented by compilation of template-dependent references. Explicit scripting property names, such as JavaScript `cell.value`, remain unchanged.

| Declaring type | Previous | Current |
| --- | --- | --- |
| `CBinding::CProxyCache` | `id` | `m_id` |
| `CBinding::CProxyCache` | `readonly` | `m_readonly` |
| `CBinding::CProxyCache` | `weak` | `m_pWeak` |
| `CBinding::CEnvironment` | `env` | `m_pEnv` |
| `CBinding::CEnvironment` | `objects` | `m_pObjects` |
| `CBinding::CEnvironment` | `classes` | `m_classes` |
| `CBinding::CEnvironment` | `proxies` | `m_proxies` |
| `CBinding::CRoot` | `environment` | `m_pEnvironment` |
| `CBinding::CRoot` | `reference` | `m_pReference` |
| `CBinding::CCellAccess` | `type` | `m_type` |
| `CBinding::CCellAccess` | `read` | `m_pRead` |
| `CBinding::CCellAccess` | `write` | `m_pWrite` |
| `CBinding::CScope` | `env` | `m_pEnv` |
| `CBinding::CScope` | `scope` | `m_pScope` |
| `CBinding` | `write_object` | `writeObject` |
| `CBinding` | `unwrap_proxy` | `unwrapProxy` |
| `CBinding` | `property_callback` | `propertyCallback` |
| `CBinding` | `get_property` | `getProperty` |
| `CBinding` | `set_property` | `setProperty` |
| `CBinding` | `cell_callback` | `cellCallback` |
| `CBinding` | `get_cell` | `getCell` |
| `CBinding` | `set_cell` | `setCell` |
| `CBinding` | `numeric_cast_callback` | `numericCastCallback` |
| `CBinding::CCallback` | `binding` | `m_binding` |
| `CBinding::CCallback` | `callable` | `m_callable` |
| `CBinding::CProxy` | `binding` | `m_binding` |
| `CBinding::CProxy` | `handle` | `m_handle` |
| `CNumericPreference` | `category` | `m_category` |
| `CNumericPreference` | `width_bits` | `m_widthBits` |
| `CNumericPreference` | `native_type` | `m_nativeType` |
| `CNumber` | `storage` | `m_storage` |
| `CNumber` | `preference` | `m_preference` |
| `CNumericCapabilities` | `distinguishes_integer_and_floating` | `m_distinguishesIntegerAndFloating` |
| `CNumericCapabilities` | `distinguishes_integer_signedness` | `m_distinguishesIntegerSignedness` |
| `CNumericCapabilities` | `prefers_integer_width` | `m_prefersIntegerWidth` |
| `CNumericCapabilities` | `prefers_floating_width` | `m_prefersFloatingWidth` |
| `CEnumerationValue` | `type` | `m_type` |
| `CEnumerationValue` | `value` | `m_value` |
| `CEnumerationValue` | `name` | `m_name` |
| `CCallableDirectory::CEntry` | `name` | `m_name` |
| `CCallableDirectory::CEntry` | `handle` | `m_handle` |
| `CNativeCallStatus` | `error` | `m_error` |
| `CNativeCallStatus` | `argument_index` | `m_argumentIndex` |
| `CNativeCallStatus` | `conversion_error` | `m_conversionError` |
| `CNativeCallStatus` | `message` | `m_message` |
| `CNativeCallResult` | `value` | `m_value` |
| `CScriptFunction<R (Args...)>` | `bind_named` | `bindNamed` |
| `CScriptFunction<R (Args...)>` | `m_directory` | `m_pDirectory` |
| `CConversionPolicy` | `integer_tolerance` | `m_integerTolerance` |
| `CConversionPolicy` | `allow_lossy` | `m_allowLossy` |
| `CConversionPolicy` | `allow_nonfinite` | `m_allowNonfinite` |
| `CConversionResult` | `value` | `m_value` |
| `CConversionResult` | `rank` | `m_rank` |
| `CConversionResult` | `error` | `m_error` |
| `CEnumMember` | `value` | `m_value` |
| `CEnumMember` | `symbol` | `m_symbol` |
| `CEnumMember` | `display_name` | `m_displayName` |
| `CMethodCandidate` | `function` | `m_function` |
| `CMethodCandidate` | `trailing_defaults` | `m_trailingDefaults` |
| `CConstructorCandidate` | `function` | `m_function` |
| `CConstructorCandidate` | `trailing_defaults` | `m_trailingDefaults` |
| `CNamedMethod` | `name` | `m_name` |
| `CNamedMethod` | `overloads` | `m_overloads` |
| `CNamedProperty` | `name` | `m_name` |
| `CNamedProperty` | `getter` | `m_getter` |
| `CNamedProperty` | `setter` | `m_setter` |
| `CClass` | `m_type` | `m_pType` |
| `CParameter` | `type` | `m_pType` |
| `CFunctionSignature` | `return_type` | `m_pReturnType` |
| `CFunctionSignature` | `parameters` | `m_parameters` |
| `CFunctionSignature` | `is_noexcept` | `m_isNoexcept` |
| `CArgumentScore` | `rank` | `m_rank` |
| `CArgumentScore` | `notation_penalty` | `m_notationPenalty` |
| `CArgumentScore` | `narrowing_penalty` | `m_narrowingPenalty` |
| `CArgumentScore` | `width_distance` | `m_widthDistance` |
| `CArgumentScore` | `qualification_penalty` | `m_qualificationPenalty` |
| `CArgumentMatch` | `score` | `m_score` |
| `CArgumentMatch` | `error` | `m_error` |
| `CInvocationResult` | `value` | `m_value` |
| `CInvocationResult` | `error` | `m_error` |
| `CInvocationResult` | `argument_index` | `m_argumentIndex` |
| `CInvocationResult` | `conversion_error` | `m_conversionError` |
| `CInvocationResult` | `message` | `m_message` |
| `CArgument` | `converted` | `m_converted` |
| `CArgument` | `retained` | `m_retained` |
| `CArgument<std::shared_ptr<T>>` | `converted` | `m_converted` |
| `CArgument<std::shared_ptr<T>>` | `retained` | `m_retained` |
| `CBaseConversion` | `source` | `m_source` |
| `CBaseConversion` | `destination` | `m_destination` |
| `CBaseConversion` | `adjust` | `m_pAdjust` |
| `CEntry` | `id` | `m_id` |
| `CEntry` | `type` | `m_type` |
| `CEntry` | `address` | `m_pAddress` |
| `CEntry` | `ownership` | `m_ownership` |
| `CEntry` | `owner` | `m_pOwner` |
| `CEntry` | `bases` | `m_pBases` |
| `CEntry` | `mutable_access` | `m_mutableAccess` |
| `CEntry` | `anchor` | `m_pAnchor` |
| `COverloadCandidate` | `function` | `m_function` |
| `COverloadCandidate` | `trailing_defaults` | `m_trailingDefaults` |
| `CCandidateRejection` | `candidate_index` | `m_candidateIndex` |
| `CCandidateRejection` | `error` | `m_error` |
| `CCandidateRejection` | `argument_index` | `m_argumentIndex` |
| `CCandidateRejection` | `conversion_error` | `m_conversionError` |
| `COverloadResolution` | `best_candidates` | `m_bestCandidates` |
| `COverloadResolution` | `rejected` | `m_rejected` |
| `COverloadResolution` | `error` | `m_error` |
| `CViableCandidate` | `index` | `m_index` |
| `CViableCandidate` | `scores` | `m_scores` |
| `COverloadCallResult` | `resolution` | `m_resolution` |
| `COverloadCallResult` | `invocation` | `m_invocation` |
| `CSharedState::CEntry` | `name` | `m_name` |
| `CSharedState::CEntry` | `value` | `m_value` |
| `CFundamentalName` | `name` | `m_name` |
| `CFundamentalName` | `id` | `m_id` |
| `CQualifiers` | `isConst` | `m_isConst` |
| `CQualifiers` | `is_volatile` | `m_isVolatile` |
| `CTypeNames::CName` | `id` | `m_id` |
| `CTypeNames::CName` | `name` | `m_name` |

## Qualification and remaining work

The standalone GCC suite, including the Node integration, no-runtime variants,
and both independent CMake contracts, passes after this tranche (40 tests).
The public header class/struct prefix scan has no remaining unmatched names;
this does not establish full naming compliance. Local and parameter pointer
names, static member constants, test-fixture fields and any missed dependent
references need further review. Generated references and formatter checks
remain outstanding.

## Pointer and parameter tranche

Compiler-resolved declarations and references were used to migrate 270 local and parameter declarations (266 pointer names and four ordinary names) across 25 C++ files. Raw and standard smart pointers, including opaque Node-API pointer typedefs, follow the pointer prefix. Reference types are not treated as pointers. Declarations with an unaccounted-for same-spelled token in their enclosing scope were left for a subsequent review; this is not a complete pointer audit. The full 40-test GCC suite, including Node, no-runtime variants, and both isolated CMake contracts, passed.

## Constant and static storage tranche

Named constants now use uppercase spellings in the native signature, ownership, conversion and Node-tag metadata. The enum specialization contract is `CEnumTraits<E>::MEMBERS` (formerly `members`); explicit symbolic and human-readable names are unchanged. Namespace-scope mutable identity counters use `g_lastId`, and selected test globals use `g_`/`g_p` prefixes. The full GCC 40-test suite passed again after these changes. Other static variables, fixture fields and names that could not be reliably classified still require review.

## Residual ILCPL pointer and fixture pass

A compiler-derived inventory identified remaining nonconforming pointer declarations in the Node binding, callable invocation, conversion, object registry and type-name code, and instance fields and method names in test fixtures. These were individually migrated, with no changes to explicit string literals or Node-API field names. All 40 standalone GCC tests passed again (including both Node variants and both consumer contracts). This pass does not establish exhaustive compliance for every identifier category, dependent template or uncompiled configuration.

The repeated compiler-derived inventory of the ILCPL test translation units reported only two namespace-scope shared-pointer globals (`g_pSharedSource` and `g_pSavedBase`), which already conform to the global pointer convention. The inventory checks a limited set of naming patterns and is not a replacement for qualified clang-tidy checks.

## Revised pointer and Boolean markers

The shared style now uses `_ptr` and `_bool` for snake_case locals and
parameters, and `p`/`b` following the existing scope prefix for pointer and
Boolean members and globals. Named constants, functions, enumerators and
non-Boolean references are unchanged. No additional string markers or compound
type markers are introduced. The advisory configuration checks raw-pointer
suffixes; Boolean and smart-pointer semantics still need comprehensive
enforcement.

A libclang 17 scan of 20 standalone test translation units (including Node)
migrated 231 pointer and 26 Boolean local/parameter declarations using
resolved references and scope collision checks, plus 15 Boolean member
declarations. 64 candidate locals were left for individual review rather than
guessing at unresolved or overlapping references. All 40 standalone Clang
CTest entries passed, including Node, no-RTTI/no-exceptions and independent
build/install contracts.

| Previous member | Current member |
| --- | --- |
| `m_allowLossy` | `m_bAllowLossy` |
| `m_allowNonfinite` | `m_bAllowNonfinite` |
| `m_collecting` | `m_bCollecting` |
| `m_const` | `m_bConst` |
| `m_distinguishesIntegerAndFloating` | `m_bDistinguishesIntegerAndFloating` |
| `m_distinguishesIntegerSignedness` | `m_bDistinguishesIntegerSignedness` |
| `m_isConst` | `m_bIsConst` |
| `m_isNoexcept` | `m_bIsNoexcept` |
| `m_isVolatile` | `m_bIsVolatile` |
| `m_mutableAccess` | `m_bMutableAccess` |
| `m_prefersFloatingWidth` | `m_bPrefersFloatingWidth` |
| `m_prefersIntegerWidth` | `m_bPrefersIntegerWidth` |
| `m_readonly` | `m_bReadonly` |
| `m_volatile` | `m_bVolatile` |

The follow-up reviewed all 25 remaining legacy `pCamelCase` spellings (208
identifier occurrences), including template-dependent references and lambda
parameters. All 40 standalone tests passed again. A fresh semantic scan of
the same 20 translation units identified two remaining variables: the Node
Boolean conversion temporary and the move-only callable's pointer capture.
Both were migrated, and all four affected normal/no-runtime and Node tests
passed. The scan is not exhaustive for uninstantiated templates or other
compiler/SDK configurations.
