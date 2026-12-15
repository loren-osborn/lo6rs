# Attach the default providers, then add tests that need explicit providers.
# Keep this module last: normal executables must exist before enumeration,
# while deliberate provider/linkage tests must not receive the defaults.

# Only LO6RS-owned executables get the convenience provider. Consumers linking
# the interface target must define their own exactly once; no exported flags.
# BUILDSYSTEM_TARGETS contains targets already created in this directory, not
# those in the independent ILCPL subdirectory. Capture that list before adding
# provider-specific tests. OBJECT libraries let us reuse the compiled empty
# schema provider without introducing a public archive dependency.
get_property(lo6rs_local_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
add_library(lo6rs_empty_metadata_provider OBJECT EXCLUDE_FROM_ALL tests/metadata_contract/empty.cpp)
target_link_libraries(lo6rs_empty_metadata_provider PRIVATE lo6rs)
# Reuse the allocator object only for targets with the same compile context.
# The opt-out is useful for diagnosing build-system/ODR issues and measuring
# clean builds. This never changes application-provided allocator contracts.
option(LO6RS_REUSE_TEST_ALLOCATOR "Reuse the default allocator in matching development targets" ON)
add_library(lo6rs_memory_default_provider OBJECT EXCLUDE_FROM_ALL tests/memory/default.cpp)
target_link_libraries(lo6rs_memory_default_provider PRIVATE lo6rs)
lo6rs_enable_warnings(lo6rs_memory_default_provider)
# Consolidated runners carry their own dispatcher definition. Keep it in the
# compile context rather than ignoring it when comparing allocator providers.
if(lo6rs_testing AND LO6RS_TEST_CONSOLIDATION AND LO6RS_REUSE_TEST_ALLOCATOR)
  add_library(lo6rs_memory_consolidated_provider OBJECT EXCLUDE_FROM_ALL tests/memory/default.cpp)
  target_link_libraries(lo6rs_memory_consolidated_provider PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_memory_consolidated_provider)
  target_compile_definitions(lo6rs_memory_consolidated_provider PRIVATE LO6RS_CONSOLIDATED_TESTS=1)
endif()

# These tests intentionally select their own provider or require no metadata.
if(lo6rs_testing)
  # Narrow native-cast and optional compiler verification gates.
  lo6rs_test(lo6rs_native_object_cast_tests tests/native_object_cast.cpp)
  target_sources(lo6rs_native_object_cast_tests PRIVATE tests/native_cast_peer.cpp)
  lo6rs_test(lo6rs_native_cast_rtti_verification_tests tests/native_object_cast.cpp)
  target_sources(lo6rs_native_cast_rtti_verification_tests PRIVATE tests/native_cast_peer.cpp)
  target_compile_definitions(lo6rs_native_cast_rtti_verification_tests PRIVATE LO6RS_VERIFY_NATIVE_CASTS=1)
  if(MSVC)
    target_compile_options(lo6rs_native_cast_rtti_verification_tests PRIVATE /GR)
  else()
    target_compile_options(lo6rs_native_cast_rtti_verification_tests PRIVATE -frtti)
  endif()
  # A config-header-only matrix, not a whole-core disabled-runtime gate.
  # MSVC's inherited /EHsc requires separate directory policy before adding
  # off-mode switches without driver diagnostics. Keep its matrix outstanding.
  if(NOT MSVC)
    foreach(rtti IN ITEMS 0 1)
      foreach(exceptions IN ITEMS 0 1)
        foreach(wrappers IN ITEMS 0 1)
          if(wrappers AND NOT exceptions)
            continue()
          endif()
          set(target lo6rs_compiler_features_${rtti}${exceptions}${wrappers})
          lo6rs_test(${target} tests/compiler_features.cpp)
          target_compile_definitions(${target} PRIVATE EXPECT_RTTI=${rtti}
            EXPECT_EXCEPTIONS=${exceptions} EXPECT_WRAPPERS=${wrappers})
          if(wrappers)
            target_compile_definitions(${target} PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
          endif()
          if(rtti)
            target_compile_options(${target} PRIVATE -frtti)
          else()
            target_compile_options(${target} PRIVATE -fno-rtti)
          endif()
          if(exceptions)
            target_compile_options(${target} PRIVATE -fexceptions)
          else()
            target_compile_options(${target} PRIVATE -fno-exceptions)
          endif()
        endforeach()
      endforeach()
    endforeach()
  endif()
  if(MSVC)
    target_compile_options(lo6rs_native_object_cast_tests PRIVATE /GR-)
  else()
    target_compile_options(lo6rs_native_object_cast_tests PRIVATE -fno-rtti)
  endif()
  # The allocation-provider ABI is usable without compiler exceptions. The
  # standard Allocator overflow boundary cannot return an ordinary result.
  lo6rs_test(lo6rs_allocator_compiler_modes_tests tests/memory/compiler_modes.cpp)
  if(NOT MSVC)
    lo6rs_test(lo6rs_allocator_disabled_tests tests/memory/compiler_modes.cpp)
    target_compile_options(lo6rs_allocator_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  foreach(allocator_target IN ITEMS lo6rs_allocator_compiler_modes_tests lo6rs_allocator_disabled_tests)
    if(TARGET ${allocator_target})
      foreach(kind array aligned)
        add_test(NAME ${allocator_target}_${kind} COMMAND ${allocator_target} ${kind})
      endforeach()
    endif()
  endforeach()
  # Narrow result-first reads have no dependency on reflection or allocator providers.
  lo6rs_test(lo6rs_result_read_tests tests/result_read.cpp)
  target_compile_definitions(lo6rs_result_read_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    target_compile_options(lo6rs_result_read_tests PRIVATE -fexceptions)
    lo6rs_test(lo6rs_result_read_disabled_tests tests/result_read.cpp)
    target_compile_definitions(lo6rs_result_read_disabled_tests PRIVATE LO6RS_TEST_DISABLED_RESULT_FEATURES=1)
    target_compile_options(lo6rs_result_read_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  foreach(result_target IN ITEMS lo6rs_result_read_tests lo6rs_result_read_disabled_tests)
    if(TARGET ${result_target})
      # The narrow scalar header must stand alone, without reflection or the
      # legacy throwing format implementations, under each compiler mode.
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-binary_scalar.cpp"
        "lo6rs/formats/binary_scalar.hpp"
        "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
        "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-integer_values.cpp"
        "lo6rs/stream/integer_values.hpp"
        "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
        "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-integers.cpp"
        "lo6rs/stream/integers.hpp"
        "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
        "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-unicode_index.cpp"
        "lo6rs/stream/unicode_index.hpp"
        "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
        "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      foreach(component text_names identity)
        lo6rs_header_probe(${result_target}
          "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-${component}.cpp"
          "lo6rs/formats/${component}.hpp"
          "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
          "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      endforeach()
      add_test(NAME ${result_target}_null_error COMMAND ${result_target} --null-error)
      add_test(NAME ${result_target}_null_context_error COMMAND ${result_target} --null-context-error)
      add_test(NAME ${result_target}_typed_null_error COMMAND ${result_target} --typed-null-error)
      add_test(NAME ${result_target}_failed_value_access COMMAND ${result_target} --failed-value-access)
      add_test(NAME ${result_target}_invalid_error_access COMMAND ${result_target} --invalid-error-access)
      add_test(NAME ${result_target}_invalid_propagation_context COMMAND ${result_target} --invalid-propagation-context)
      if(result_target STREQUAL "lo6rs_result_read_disabled_tests")
        add_test(NAME ${result_target}_disabled_throw_context COMMAND ${result_target} --disabled-throw-context)
      else()
        add_test(NAME ${result_target}_invalid_propagation_scope COMMAND ${result_target} --invalid-propagation-scope)
      endif()
    endif()
  endforeach()
  # Metadata vocabulary construction is independent of reflected CType behavior.
  lo6rs_test(lo6rs_metadata_result_tests tests/metadata_contract/results.cpp)
  target_sources(lo6rs_metadata_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_metadata_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_metadata_result_disabled_tests tests/metadata_contract/results.cpp)
    target_sources(lo6rs_metadata_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_metadata_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  # Physical evidence paths preserve application-backed scratch allocation.
  lo6rs_test(lo6rs_asset_context_result_tests tests/asset_context_results.cpp)
  target_sources(lo6rs_asset_context_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_asset_context_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_asset_context_result_disabled_tests tests/asset_context_results.cpp)
    target_sources(lo6rs_asset_context_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_asset_context_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  foreach(result_target IN ITEMS lo6rs_asset_context_result_tests lo6rs_asset_context_result_disabled_tests)
    if(TARGET ${result_target})
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-native_scalar_codec.cpp"
        "lo6rs/formats/native_scalar_codec.hpp" "" "")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-text_evidence.cpp"
        "lo6rs/formats/text_evidence.hpp" "" "")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-collections.cpp"
        "lo6rs/stream/collections.hpp" "" "")
      lo6rs_header_probe(${result_target}
        "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-native_collection_codec.cpp"
        "lo6rs/formats/native_collection_codec.hpp" "" "")
      foreach(component text_fields field_dispatch)
        lo6rs_header_probe(${result_target}
          "${CMAKE_CURRENT_BINARY_DIR}/result-header-tests/${result_target}-${component}.cpp"
          "lo6rs/formats/${component}.hpp"
          "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n"
          "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      endforeach()
    endif()
  endforeach()
  lo6rs_test(lo6rs_identity_binding_result_tests tests/identity_binding_results.cpp)
  target_sources(lo6rs_identity_binding_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_identity_binding_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_identity_binding_result_disabled_tests tests/identity_binding_results.cpp)
    target_sources(lo6rs_identity_binding_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_identity_binding_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_physical_evidence_result_tests tests/physical_evidence_results.cpp)
  target_sources(lo6rs_physical_evidence_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_physical_evidence_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_physical_evidence_result_disabled_tests tests/physical_evidence_results.cpp)
    target_sources(lo6rs_physical_evidence_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_physical_evidence_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_text_graph_result_tests tests/text_graph_results.cpp)
  target_sources(lo6rs_text_graph_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_text_graph_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_text_graph_result_disabled_tests tests/text_graph_results.cpp)
    target_sources(lo6rs_text_graph_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_text_graph_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_format_result_tests tests/format_results.cpp)
  target_sources(lo6rs_format_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_format_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_format_result_disabled_tests tests/format_results.cpp)
    target_sources(lo6rs_format_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_format_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_native_variant_result_tests tests/native_variant_results.cpp)
  target_sources(lo6rs_native_variant_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_native_variant_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_native_variant_result_disabled_tests tests/native_variant_results.cpp)
    target_sources(lo6rs_native_variant_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_native_variant_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  # Reflection still contains legacy throwing contracts; do not advertise a
  # compiler-exceptions-disabled target until those contracts have migrated.
  lo6rs_test(lo6rs_semantic_variant_result_tests tests/semantic_variant_results.cpp)
  target_sources(lo6rs_semantic_variant_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_semantic_variant_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_native_associative_result_tests tests/native_associative_results.cpp)
  target_sources(lo6rs_native_associative_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_native_associative_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_native_associative_result_disabled_tests tests/native_associative_results.cpp)
    target_sources(lo6rs_native_associative_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_native_associative_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_semantic_associative_result_tests tests/semantic_associative_results.cpp)
  target_sources(lo6rs_semantic_associative_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_semantic_associative_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_bitfield_result_tests tests/bitfield_results.cpp)
  target_sources(lo6rs_bitfield_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_bitfield_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_schema_fingerprint_result_tests tests/schema_fingerprint_results.cpp)
  target_sources(lo6rs_schema_fingerprint_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_schema_fingerprint_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_schema_fingerprint_result_disabled_tests tests/schema_fingerprint_results.cpp)
    target_sources(lo6rs_schema_fingerprint_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_schema_fingerprint_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_binary_class_metadata_result_tests tests/binary_class_metadata_results.cpp)
  target_sources(lo6rs_binary_class_metadata_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_binary_class_metadata_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_binary_class_metadata_result_disabled_tests tests/binary_class_metadata_results.cpp)
    target_sources(lo6rs_binary_class_metadata_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_binary_class_metadata_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_stream_value_configuration_result_tests tests/stream_value_configuration_results.cpp)
  target_sources(lo6rs_stream_value_configuration_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_stream_value_configuration_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_stream_value_configuration_result_disabled_tests tests/stream_value_configuration_results.cpp)
    target_sources(lo6rs_stream_value_configuration_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_stream_value_configuration_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_wire_dictionary_result_tests tests/wire_dictionary_results.cpp)
  target_sources(lo6rs_wire_dictionary_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_wire_dictionary_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_wire_dictionary_result_disabled_tests tests/wire_dictionary_results.cpp)
    target_sources(lo6rs_wire_dictionary_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_wire_dictionary_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_stored_class_dictionary_result_tests tests/stored_class_dictionary_results.cpp)
  target_sources(lo6rs_stored_class_dictionary_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_stored_class_dictionary_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_stored_class_dictionary_result_disabled_tests tests/stored_class_dictionary_results.cpp)
    target_sources(lo6rs_stored_class_dictionary_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_stored_class_dictionary_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_stored_string_dictionary_result_tests tests/stored_string_dictionary_results.cpp)
  target_sources(lo6rs_stored_string_dictionary_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_stored_string_dictionary_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_stored_string_dictionary_result_disabled_tests tests/stored_string_dictionary_results.cpp)
    target_sources(lo6rs_stored_string_dictionary_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_stored_string_dictionary_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_binary_string_section_result_tests tests/binary_string_section_results.cpp)
  target_sources(lo6rs_binary_string_section_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_binary_string_section_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang" AND NOT MSVC)
    lo6rs_test(lo6rs_binary_string_section_result_disabled_tests tests/binary_string_section_results.cpp)
    target_sources(lo6rs_binary_string_section_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_binary_string_section_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_registry_result_tests tests/registry_results.cpp)
  target_sources(lo6rs_registry_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_registry_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  if(NOT MSVC)
    lo6rs_test(lo6rs_registry_result_disabled_tests tests/registry_results.cpp)
    target_sources(lo6rs_registry_result_disabled_tests PRIVATE tests/memory/default.cpp)
    target_compile_options(lo6rs_registry_result_disabled_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  # Result-native configured framing and planning, including actual compiler-disabled execution.
  foreach(component continuation field section_plan string_factory framed_value base64 byte_transform array_transform checksum_field indented_field object_view bit_component bit_frame)
    set(target lo6rs_${component}_result_tests)
    lo6rs_test(${target} tests/${component}_results.cpp)
    target_sources(${target} PRIVATE tests/memory/default.cpp)
    target_compile_definitions(${target} PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
    if(NOT MSVC)
      set(disabled_target lo6rs_${component}_result_disabled_tests)
      lo6rs_test(${disabled_target} tests/${component}_results.cpp)
      target_sources(${disabled_target} PRIVATE tests/memory/default.cpp)
      target_compile_options(${disabled_target} PRIVATE -fno-exceptions -fno-rtti)
    endif()
  endforeach()
  if(LO6RS_TEST_ZLIB_ADAPTER)
    lo6rs_test(lo6rs_deflate_result_tests tests/deflate_result.cpp)
    target_sources(lo6rs_deflate_result_tests PRIVATE tests/memory/default.cpp)
    target_link_libraries(lo6rs_deflate_result_tests PRIVATE ZLIB::ZLIB)
    target_compile_definitions(lo6rs_deflate_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
    if(NOT MSVC)
      lo6rs_test(lo6rs_deflate_result_disabled_tests tests/deflate_result.cpp)
      target_sources(lo6rs_deflate_result_disabled_tests PRIVATE tests/memory/default.cpp)
      target_link_libraries(lo6rs_deflate_result_disabled_tests PRIVATE ZLIB::ZLIB)
      target_compile_options(lo6rs_deflate_result_disabled_tests PRIVATE -fno-exceptions -fno-rtti)
    endif()
  endif()
  # Backend identity is independent of reflected core and type-erased storage.
  lo6rs_test(lo6rs_editor_backend_identity_tests tests/editor_backend_identity.cpp)
  target_sources(lo6rs_editor_backend_identity_tests PRIVATE tests/editor_backend_identity_peer.cpp)
  if(MSVC)
    target_compile_options(lo6rs_editor_backend_identity_tests PRIVATE /GR-)
  else()
    target_compile_options(lo6rs_editor_backend_identity_tests PRIVATE -fno-rtti -fno-exceptions)
  endif()
  lo6rs_test(lo6rs_memory_any_tests tests/memory/any.cpp)
  # Exercise the same storage and checked cast contracts without compiler RTTI.
  lo6rs_test(lo6rs_memory_any_no_rtti_tests tests/memory/any.cpp)
  target_compile_definitions(lo6rs_memory_any_no_rtti_tests PRIVATE LO6RS_TEST_ANY_NO_RTTI=1)
  if(MSVC)
    target_compile_options(lo6rs_memory_any_no_rtti_tests PRIVATE /GR-)
  else()
    target_compile_options(lo6rs_memory_any_no_rtti_tests PRIVATE -fno-rtti)
  endif()
  # Fundamental built-in metadata needs allocation but no application schema.
  lo6rs_test(lo6rs_builtin_metadata_bootstrap_tests tests/builtin_metadata_bootstrap.cpp)
  target_sources(lo6rs_builtin_metadata_bootstrap_tests PRIVATE tests/memory/default.cpp)
  # Pure value descriptors intentionally do not need a metadata provider.
  lo6rs_test(lo6rs_reflection_value_only_tests tests/reflection_value_only.cpp)
  # Descriptor identity and storage must not depend on compiler RTTI.
  if(MSVC)
    target_compile_options(lo6rs_reflection_value_only_tests PRIVATE /GR-)
  else()
    target_compile_options(lo6rs_reflection_value_only_tests PRIVATE -fno-rtti)
  endif()
  target_sources(lo6rs_reflection_value_only_tests PRIVATE tests/memory/default.cpp)
  lo6rs_test(lo6rs_resource_list_narrow_tests tests/resource_list_narrow.cpp)
  target_sources(lo6rs_resource_list_narrow_tests PRIVATE tests/memory/default.cpp)
  # Standalone documentation programs supply their own providers.
  include(tests/documentation/examples.cmake)
  lo6rs_test(lo6rs_metadata_publication_result_tests tests/metadata_publication_results.cpp)
  target_sources(lo6rs_metadata_publication_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_metadata_publication_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_resource_index_result_tests tests/resource_index_results.cpp)
  target_sources(lo6rs_resource_index_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_resource_index_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_resource_retention_result_tests tests/resource_retention_results.cpp)
  target_sources(lo6rs_resource_retention_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_resource_retention_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_list_reference_result_tests tests/list_reference_results.cpp)
  target_sources(lo6rs_list_reference_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_list_reference_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_resource_mapping_result_tests tests/resource_mapping_results.cpp)
  target_sources(lo6rs_resource_mapping_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_resource_mapping_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_class_registration_result_tests tests/class_registration_results.cpp)
  target_sources(lo6rs_class_registration_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_class_registration_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_enumeration_capability_result_tests tests/enumeration_capability_results.cpp)
  target_sources(lo6rs_enumeration_capability_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_enumeration_capability_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_compatibility_profile_result_tests tests/compatibility_profile_results.cpp)
  target_sources(lo6rs_compatibility_profile_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_compatibility_profile_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_object_reference_result_tests tests/object_reference_results.cpp)
  target_sources(lo6rs_object_reference_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_object_reference_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_dynamic_property_result_tests tests/dynamic_property_results.cpp)
  target_sources(lo6rs_dynamic_property_result_tests PRIVATE tests/memory/default.cpp tests/metadata_contract/empty.cpp)
  target_compile_definitions(lo6rs_dynamic_property_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_collection_capability_result_tests tests/collection_capability_results.cpp)
  target_sources(lo6rs_collection_capability_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_collection_capability_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_semantic_default_result_tests tests/semantic_default_results.cpp)
  target_sources(lo6rs_semantic_default_result_tests PRIVATE tests/memory/default.cpp)
  target_compile_definitions(lo6rs_semantic_default_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_runtime_value_result_tests tests/runtime_value_results.cpp)
  target_sources(lo6rs_runtime_value_result_tests PRIVATE tests/memory/provider.cpp)
  target_compile_definitions(lo6rs_runtime_value_result_tests PRIVATE LO6RS_ENABLE_EXCEPTIONS=1)
  lo6rs_test(lo6rs_runtime_values_tests tests/runtime_values.cpp)
  add_test(NAME lo6rs_runtime_native_probe COMMAND lo6rs_runtime_values_tests --native-probe)
  set_tests_properties(lo6rs_runtime_values_tests lo6rs_runtime_native_probe PROPERTIES TIMEOUT 60)
  # The native probe is a standard-library diagnostic, not a Boost backend test.
  # Leave it visible in the inventory, but do not gate the alternative backend on it.
  if(lo6rs_use_boost_any)
    set_tests_properties(lo6rs_runtime_native_probe PROPERTIES DISABLED TRUE)
  endif()
  target_sources(lo6rs_runtime_values_tests PRIVATE tests/memory/provider.cpp $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
  add_executable(lo6rs_memory_contracts tests/memory/main.cpp tests/memory/provider.cpp $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
  target_link_libraries(lo6rs_memory_contracts PRIVATE lo6rs)
  # MSVC Debug STL iterator proxies can allocate inside noexcept operations.
  # Isolate fault-injection sweeps from that bookkeeping, not from LO6RS's
  # allocation provider. Compile every TU (including the metadata provider)
  # with matching settings; never export them through lo6rs::core.
  function(lo6rs_failure_sweep target source)
    add_executable(${target} ${source} tests/memory/provider.cpp tests/metadata_contract/empty.cpp)
    target_link_libraries(${target} PRIVATE lo6rs)
    if(MSVC)
      target_compile_definitions(${target} PRIVATE "$<$<CONFIG:Debug>:_ITERATOR_DEBUG_LEVEL=0>"
        "$<$<CONFIG:Debug>:LO6RS_TEST_MSVC_FAILURE_SWEEP=1>")
    endif()
  endfunction()
  set(memory_sweep_target lo6rs_memory_contracts)
  if(MSVC)
    lo6rs_failure_sweep(lo6rs_memory_failure_sweeps tests/memory/main.cpp)
    set(memory_sweep_target lo6rs_memory_failure_sweeps)
  endif()
  foreach(case startup location containers shared overflow failure objects constructor_failure ordinary_constructor_failure unique adoption adoption_failure catalog reflected_sequence catalog_failure editor_failure zero)
    if(case STREQUAL "catalog_failure" OR case STREQUAL "editor_failure")
      add_test(NAME memory.${case} COMMAND ${memory_sweep_target} ${case})
    else()
      add_test(NAME memory.${case} COMMAND lo6rs_memory_contracts ${case})
    endif()
    set_tests_properties(memory.${case} PROPERTIES TIMEOUT 60)
  endforeach()
  lo6rs_failure_sweep(lo6rs_owned_value_failure tests/memory/owned_value_failure.cpp)
  add_test(NAME memory.owned_value_failure COMMAND lo6rs_owned_value_failure)
  lo6rs_failure_sweep(lo6rs_supplementary_metadata_failure tests/memory/supplementary_metadata_failure.cpp)
  add_test(NAME memory.supplementary_metadata_failure COMMAND lo6rs_supplementary_metadata_failure)
  set_tests_properties(memory.supplementary_metadata_failure PROPERTIES TIMEOUT 45)
  add_executable(lo6rs_context_binding_failure tests/memory/context_binding.cpp tests/memory/provider.cpp $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
  target_link_libraries(lo6rs_context_binding_failure PRIVATE lo6rs)
  add_test(NAME memory.context_binding_failure COMMAND lo6rs_context_binding_failure)
  lo6rs_failure_sweep(lo6rs_editor_publication_failure tests/memory/editor_publication.cpp)
  add_test(NAME memory.editor_publication_failure COMMAND lo6rs_editor_publication_failure)
  add_executable(lo6rs_pmr_contracts tests/memory/pmr.cpp tests/memory/provider.cpp $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
  target_link_libraries(lo6rs_pmr_contracts PRIVATE lo6rs)
  foreach(case startup default_unchanged alignment zero nested equality pool failure reflected editor destination_resource localization scripting custom_format custom_specialization validation location owned_names opaque_spelling opaque_metadata pmr_sequence pmr_sequence_destination)
    add_test(NAME memory.pmr.${case} COMMAND lo6rs_pmr_contracts ${case})
  endforeach()
  foreach(format text binary wire)
    foreach(case roundtrip limit failure truncated)
      add_test(NAME memory.pmr.${format}.${case} COMMAND lo6rs_pmr_contracts ${format}.${case})
    endforeach()
  endforeach()
  # Link the exact same caller object against two different providers.
  add_library(lo6rs_memory_caller OBJECT tests/memory/link.cpp)
  target_link_libraries(lo6rs_memory_caller PRIVATE lo6rs)
  add_executable(lo6rs_memory_default $<TARGET_OBJECTS:lo6rs_memory_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider>)
  target_link_libraries(lo6rs_memory_default PRIVATE lo6rs)
  add_test(NAME memory.default_provider COMMAND lo6rs_memory_default)
  add_executable(lo6rs_memory_custom $<TARGET_OBJECTS:lo6rs_memory_caller> tests/memory/provider.cpp)
  target_link_libraries(lo6rs_memory_custom PRIVATE lo6rs)
  add_test(NAME memory.same_caller_custom_provider COMMAND lo6rs_memory_custom)
  lo6rs_negative(reject_missing_allocator "undefined reference|unresolved external|Undefined symbols|LNK2019" $<TARGET_OBJECTS:lo6rs_memory_caller>)
  lo6rs_negative(reject_duplicate_allocator "multiple definition|duplicate symbol|already defined|LNK2005" $<TARGET_OBJECTS:lo6rs_memory_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider> tests/memory/duplicate.cpp)
endif()


# Startup and linker contracts for application-provided metadata.
if(lo6rs_testing)
  # Separate application provider TU, never link the empty provider here.
  lo6rs_test(lo6rs_metadata_contract_tests tests/metadata_contract/main.cpp)
  target_sources(lo6rs_metadata_contract_tests PRIVATE tests/metadata_contract/provider.cpp tests/memory/default.cpp)
  if(MSVC)
    # Invalid metadata can terminate before main; configure the test CRT first.
    target_sources(lo6rs_metadata_contract_tests PRIVATE tests/noninteractive_startup.cpp)
  endif()
  foreach(kind class property)
    add_test(NAME metadata.startup_missing_${kind} COMMAND ${CMAKE_COMMAND}
      "-DPROGRAM=$<TARGET_FILE:lo6rs_metadata_contract_tests>" "-DKIND=${kind}"
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/metadata_contract/startup_failure.cmake)
  endforeach()
  add_library(lo6rs_metadata_caller OBJECT tests/metadata_contract/link.cpp)
  target_link_libraries(lo6rs_metadata_caller PRIVATE lo6rs)
  add_executable(lo6rs_metadata_empty_link $<TARGET_OBJECTS:lo6rs_metadata_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider> $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
  target_link_libraries(lo6rs_metadata_empty_link PRIVATE lo6rs)
  add_test(NAME metadata.empty_provider_link COMMAND lo6rs_metadata_empty_link)
  lo6rs_negative(reject_missing_metadata_provider "application_metadata_schema" $<TARGET_OBJECTS:lo6rs_metadata_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider>)
  lo6rs_negative(reject_duplicate_metadata_provider "multiple definition.*application_metadata_schema|duplicate symbol.*application_metadata_schema|application_metadata_schema.*already defined|LNK2005.*application_metadata_schema" $<TARGET_OBJECTS:lo6rs_metadata_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider> $<TARGET_OBJECTS:lo6rs_empty_metadata_provider> tests/metadata_contract/duplicate.cpp)
endif()


# Runtime definition tests run producer/consumer processes with distinct state.
if(lo6rs_testing)
  add_executable(lo6rs_runtime_layouts_tests tests/runtime_layouts.cpp tests/metadata_contract/provider.cpp tests/memory/provider.cpp)
  target_link_libraries(lo6rs_runtime_layouts_tests PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_runtime_layouts_tests)
  add_test(NAME lo6rs_runtime_layouts_tests COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:lo6rs_runtime_layouts_tests>"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-layout-fixtures"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_classes.cmake)
endif()


# Script declaration tests use the same cross-process harness with their own files.
if(lo6rs_testing)
  add_executable(lo6rs_script_class_declarations_tests tests/script_class_declarations.cpp tests/metadata_contract/provider.cpp tests/memory/default.cpp)
  target_link_libraries(lo6rs_script_class_declarations_tests PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_script_class_declarations_tests)
  add_test(NAME lo6rs_script_class_declarations_tests COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:lo6rs_script_class_declarations_tests>"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/script-class-fixtures"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_classes.cmake)
endif()

if(lo6rs_testing)
  # Frozen counted-format fixtures remain explicitly selectable in these test programs.
  foreach(target lo6rs_unknown_tests lo6rs_unknown_classes_tests lo6rs_unknown_inference_tests
      lo6rs_unknown_definitions_tests lo6rs_runtime_classes_tests lo6rs_runtime_values_tests
      lo6rs_graph_rollback_tests lo6rs_address_identity_tests lo6rs_graph_tests lo6rs_split_unknown
      lo6rs_pmr_contracts lo6rs_metadata_contract_tests lo6rs_generated_bridges_tests lo6rs_owned_value_failure)
    target_include_directories(${target} PRIVATE ${contract_dir})
    target_compile_definitions(${target} PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  endforeach()
endif()

# Select the allocator after all target-local configuration (including the
# frozen format fixtures above) is known.

# The frozen counted-format suite has a second identical compile context.
# Keep a separate provider: the application's format definition must not
# be mixed with the ordinary core, even for a small allocation-only TU.
if(lo6rs_testing AND LO6RS_REUSE_TEST_ALLOCATOR)
  add_library(lo6rs_memory_merge_text_provider OBJECT EXCLUDE_FROM_ALL tests/memory/default.cpp)
  target_link_libraries(lo6rs_memory_merge_text_provider PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_memory_merge_text_provider)
  target_include_directories(lo6rs_memory_merge_text_provider PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_memory_merge_text_provider PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
endif()

foreach(target IN LISTS lo6rs_local_targets)
  get_target_property(kind ${target} TYPE)
  if(kind STREQUAL "EXECUTABLE")
    if(NOT target STREQUAL "lo6rs_alife" AND NOT target STREQUAL "lo6rs_alife_lua"
        AND NOT target STREQUAL "lo6rs_alife_model_contract"
        AND NOT target STREQUAL "lo6rs_alife_simulation_contract")
      lo6rs_select_test_allocator(${target} allocator_provider)
      if(allocator_provider)
        target_sources(${target} PRIVATE $<TARGET_OBJECTS:${allocator_provider}>)
      else()
        target_sources(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/memory/default.cpp")
      endif()
      target_sources(${target} PRIVATE $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
    endif()
  endif()
endforeach()

# The configured-binary fixture defines the same reflection schema for three
# independent test executables. Preserve separate processes and all header
# probes, but avoid compiling the identical fixture once per executable.
if(lo6rs_testing)
  option(LO6RS_REUSE_BINARY_TEST_FIXTURE "Reuse the configured-binary test fixture" ON)
  add_library(lo6rs_binary_test_fixture OBJECT EXCLUDE_FROM_ALL tests/configured_binary/fixture.cpp)
  target_link_libraries(lo6rs_binary_test_fixture PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_binary_test_fixture)
  foreach(target lo6rs_configured_binary_tests lo6rs_binary_schema_validation_tests
      lo6rs_resource_mapping_validation_tests)
    lo6rs_same_test_compile_context(${target} lo6rs_binary_test_fixture matching_context)
    if(LO6RS_REUSE_BINARY_TEST_FIXTURE AND matching_context)
      target_sources(${target} PRIVATE $<TARGET_OBJECTS:lo6rs_binary_test_fixture>)
    else()
      target_sources(${target} PRIVATE tests/configured_binary/fixture.cpp)
    endif()
  endforeach()
endif()
