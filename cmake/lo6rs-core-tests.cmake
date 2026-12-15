# Core regression executables, independent-header probes and the optional fuzzer.
# The provider pass later attaches default allocator/metadata implementations
# to ordinary executables. Do not move provider-specific tests into this file.

if(lo6rs_testing)
  lo6rs_contract_suite(codec)
  lo6rs_contract_suite(catalog)
  lo6rs_contract_suite(object)
  lo6rs_contract_suite(presentation)

  # Larger suites use separate fixture translation units but one test executable.
  lo6rs_test(lo6rs_tests tests/main.cpp)
  lo6rs_test(lo6rs_error_reflection_tests tests/error_reflection.cpp)
  lo6rs_test(lo6rs_configured_binary_tests tests/configured_binary.cpp)
  target_sources(lo6rs_configured_binary_tests PRIVATE
    tests/configured_binary/bounded_recovery.cpp
    tests/configured_binary/composition.cpp
    tests/configured_binary/dynamic_properties.cpp
    tests/configured_binary/field_recovery.cpp
    tests/configured_binary/headers.cpp
    tests/configured_binary/schema.cpp
    tests/configured_binary/validation.cpp)
  lo6rs_test(lo6rs_binary_compatibility_authority_tests tests/binary_compatibility_authority.cpp)
  lo6rs_test(lo6rs_contextual_editor_tests tests/contextual_editor.cpp)
  lo6rs_test(lo6rs_binary_schema_validation_tests tests/binary_schema_validation.cpp)
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/digest_io.cpp" "lo6rs/binary/digest_io.hpp" "" "")
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_graph.cpp"
    "lo6rs/stream/wire_graph.hpp" "" "")
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_reconciliation_dictionaries.cpp"
    "lo6rs/stream/wire_reconciliation_dictionaries.hpp" "" "")
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/class_metadata_codec.cpp"
    "lo6rs/binary/class_metadata_codec.hpp" ""
    "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/reader_knowledge.cpp"
    "lo6rs/binary/reader_knowledge.hpp" ""
    "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_test(lo6rs_resource_mapping_validation_tests tests/resource_mapping_validation.cpp)
  lo6rs_header_probe(lo6rs_resource_mapping_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/resource_mapping_validation.cpp"
    "lo6rs/binary/resource_mapping_validation.hpp" "" "")
  lo6rs_test(lo6rs_binary_string_dictionary_tests tests/binary_string_dictionary.cpp)
  lo6rs_header_probe(lo6rs_binary_string_dictionary_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/dictionary_storage.cpp"
    "lo6rs/binary/dictionary_storage.hpp" "" "")
  lo6rs_header_probe(lo6rs_binary_schema_validation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/class_dictionary_storage.cpp"
    "lo6rs/binary/class_dictionary_storage.hpp" "" "")
  lo6rs_test(lo6rs_binary_section_directory_tests tests/binary_section_directory.cpp)
  lo6rs_test(lo6rs_stream_components_tests tests/stream_components.cpp)
  target_sources(lo6rs_stream_components_tests PRIVATE
    tests/stream_components/boundaries.cpp
    tests/stream_components/collections.cpp
    tests/stream_components/composition.cpp
    tests/stream_components/empty_sections.cpp
    tests/stream_components/external_sections.cpp
    tests/stream_components/fixture.cpp
    tests/stream_components/primitives.cpp)
  # Compile each stream component as the first and only include in its own TU.
  # This guards the new dependency boundaries against hidden include-order needs.
  foreach(component boundaries dictionary indices collections sections strings integers fields
      framed_values graph_envelopes values)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/${component}.cpp")
    # Only graph envelopes need the configured format inventory. A deliberately
    # missing configuration detects accidental registry dependencies elsewhere.
    set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    if(component STREQUAL "graph_envelopes")
      set(registry_guard "")
    endif()
    lo6rs_header_probe(lo6rs_stream_components_tests "${probe}" "lo6rs/stream/${component}.hpp" "${registry_guard}" "")
  endforeach()
  # Native format headers must be independently includable without selecting a
  # document's ConfiguredFormats, except for the registry and graph table.
  foreach(component contracts opaque opaque_data sessions context byte_io integer_io numbers text_write text_evidence legacy_text text text_graph_reference text_graph_scan generic_dispatch
      binary descriptor sequence value_codecs collection_codecs identity envelope factory
      associative registry graph_table)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/format-header-tests/${component}.cpp")
    set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    if(component STREQUAL "registry" OR component STREQUAL "graph_table")
      set(registry_guard "")
    endif()
    lo6rs_header_probe(lo6rs_stream_components_tests "${probe}" "lo6rs/formats/${component}.hpp" "${registry_guard}" "")
  endforeach()
  # Each Binary responsibility can be included without relying on umbrella order.
  foreach(component policies layouts header configuration plan io type_description recovery
      string_dictionary class_dictionary session document_transport document)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/${component}.cpp")
    set(registry_guard "")
    if(component MATCHES "^(policies|layouts|header|io|string_dictionary)$")
      set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    # The physical layer may select a format inventory, but must not depend on
    # full class metadata or registration. Pure policies still avoid CObject.
    set(reflection_guard "")
    if(component STREQUAL "policies")
      set(reflection_guard "namespace lo6rs { class CObject; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\n")
    elseif(component MATCHES "^(layouts|header|configuration|plan|io|string_dictionary|document_transport)$")
      set(reflection_guard "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    lo6rs_header_probe(lo6rs_configured_binary_tests "${probe}" "lo6rs/binary/${component}.hpp" "${registry_guard}" "${reflection_guard}")
  endforeach()
  # Each reflected serialization responsibility can be included independently.
  foreach(component field_selection generic_values generic_edits dynamic_fields object_write
      recovery_candidates property_overrides asset_values recovered_metadata population read_options object_read inline_objects)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/${component}.cpp")
    lo6rs_header_probe(lo6rs_configured_binary_tests "${probe}" "lo6rs/serialization/${component}.hpp" "" "")
  endforeach()
  lo6rs_test(lo6rs_bit_cursor_tests tests/bit_cursor.cpp)
  lo6rs_header_probe(lo6rs_bit_cursor_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bit_cursor.cpp"
    "lo6rs/stream/bit_cursor.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_bit_stream_tests tests/bit_stream.cpp)
  lo6rs_header_probe(lo6rs_bit_stream_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bit_stream.cpp"
    "lo6rs/stream/bit_stream.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_bit_component_tests tests/bit_components.cpp)
  lo6rs_header_probe(lo6rs_bit_component_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bit_components.cpp"
    "lo6rs/stream/bit_components.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_bounded_bits_tests tests/bounded_bits.cpp)
  lo6rs_header_probe(lo6rs_bounded_bits_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bounded_bits.cpp"
    "lo6rs/stream/bounded_bits.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_packed_record_tests tests/packed_record.cpp)
  lo6rs_header_probe(lo6rs_packed_record_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bit_record_values.cpp"
    "lo6rs/stream/bit_record_values.hpp" "" "")
  lo6rs_test(lo6rs_packed_stream_tests tests/packed_stream.cpp)
  lo6rs_header_probe(lo6rs_packed_stream_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_stream.cpp"
    "lo6rs/stream/record_stream.hpp" "" "")
  lo6rs_test(lo6rs_lazy_bit_reference_tests tests/lazy_bit_references.cpp)
  lo6rs_test(lo6rs_bit_frame_tests tests/bit_frames.cpp)
  lo6rs_header_probe(lo6rs_bit_frame_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/bit_frames.cpp"
    "lo6rs/stream/bit_frames.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_framed_index_tests tests/framed_index.cpp)
  lo6rs_header_probe(lo6rs_framed_index_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/framed_index_values.cpp"
    "lo6rs/stream/framed_values.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_delimited_field_tests tests/delimited_fields.cpp)
  lo6rs_header_probe(lo6rs_delimited_field_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/delimited_fields.cpp"
    "lo6rs/stream/fields.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_indented_field_tests tests/indented_fields.cpp)
  lo6rs_header_probe(lo6rs_indented_field_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/indented_fields.cpp"
    "lo6rs/stream/indented_fields.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_unicode_string_tests tests/unicode_strings.cpp)
  lo6rs_header_probe(lo6rs_unicode_string_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/unicode_strings.cpp"
    "lo6rs/stream/unicode.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_numeric_encoding_tests tests/numeric_encodings.cpp)
  lo6rs_header_probe(lo6rs_numeric_encoding_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/numeric_encodings.cpp"
    "lo6rs/stream/numeric.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_variable_integer_tests tests/variable_integers.cpp)
  lo6rs_header_probe(lo6rs_variable_integer_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/variable_integers.cpp"
    "lo6rs/stream/variable_integers.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_stream_field_contract_tests tests/stream_field_contract.cpp)
  lo6rs_test(lo6rs_stream_record_layout_tests tests/stream_record_layout.cpp)
  lo6rs_test(lo6rs_recursive_record_value_tests tests/recursive_record_values.cpp)
  lo6rs_test(lo6rs_owned_record_value_tests tests/owned_record_values.cpp)
  lo6rs_test(lo6rs_named_record_slot_tests tests/named_record_slots.cpp)
  lo6rs_header_probe(lo6rs_named_record_slot_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_named_slots.cpp"
    "lo6rs/stream/record_named_slots.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_owned_record_value_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/record_ownership.cpp"
    "lo6rs/serialization/record_ownership.hpp" "" "")
  lo6rs_header_probe(lo6rs_recursive_record_value_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/recursive_record_values.cpp"
    "lo6rs/stream/recursive_record_values.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_test(lo6rs_mixed_record_strings_tests tests/mixed_record_strings.cpp)
  lo6rs_test(lo6rs_ordered_line_tests tests/ordered_lines.cpp)
  lo6rs_test(lo6rs_ordered_line_record_tests tests/ordered_line_record.cpp)
  lo6rs_test(lo6rs_binary_object_value_tests tests/binary_object_values.cpp)
  lo6rs_header_probe(lo6rs_binary_object_value_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/binary_object_values.cpp"
    "lo6rs/serialization/binary_object_values.hpp" "" "")
  lo6rs_test(lo6rs_ordered_object_value_tests tests/ordered_object_values.cpp)
  lo6rs_header_probe(lo6rs_ordered_object_value_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/ordered_object_values.cpp"
    "lo6rs/serialization/ordered_object_values.hpp" "" "")
  lo6rs_header_probe(lo6rs_ordered_line_record_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/ordered_line_values.cpp"
    "lo6rs/stream/ordered_line_values.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_ordered_line_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/ordered_lines.cpp"
    "lo6rs/stream/ordered_lines.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_stream_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_locals.cpp"
    "lo6rs/stream/record_locals.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_stream_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_values.cpp"
    "lo6rs/stream/record_values.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_header_probe(lo6rs_stream_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_layout.cpp"
    "lo6rs/stream/record_layout.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_test(lo6rs_base64_payload_tests tests/base64_payload.cpp)
  lo6rs_header_probe(lo6rs_base64_payload_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/base64.cpp"
    "lo6rs/stream/base64.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_promoted_edit_tests tests/promoted_edit.cpp)
  lo6rs_test(lo6rs_stream_profiles_tests tests/stream_profiles.cpp)
  lo6rs_header_probe(lo6rs_stream_profiles_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/document.cpp"
    "lo6rs/stream/document.hpp" "" "static_assert(sizeof(lo6rs::serialization::CCompiledStreamFormat) > 0);\n")
  lo6rs_header_probe(lo6rs_stream_profiles_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/configured_stream.cpp"
    "lo6rs/configured_stream.hpp" "" "static_assert(sizeof(lo6rs::serialization::CPreparedSerializationPlan) > 0);\n")
  lo6rs_test(lo6rs_serialization_modes_tests tests/serialization_modes.cpp)
  lo6rs_test(lo6rs_serialization_dispatch_tests tests/serialization_dispatch.cpp)
  lo6rs_test(lo6rs_text_structural_objects_tests tests/text_structural_objects.cpp)
  lo6rs_test(lo6rs_binary_inline_bodies_tests tests/binary_inline_bodies.cpp)
  lo6rs_header_probe(lo6rs_binary_inline_bodies_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/binary_inline_dispatch.cpp"
    "lo6rs/serialization/binary_inline_dispatch.hpp" "" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_test(lo6rs_text_document_bodies_tests tests/text_document_bodies.cpp)
  lo6rs_header_probe(lo6rs_text_document_bodies_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/text_body_dispatch.cpp"
    "lo6rs/serialization/text_body_dispatch.hpp" "" "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
  lo6rs_test(lo6rs_structural_lists_tests tests/structural_lists.cpp)
  lo6rs_header_probe(lo6rs_text_structural_objects_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/text_object.cpp"
    "lo6rs/serialization/text_object.hpp" "" "")
  lo6rs_test(lo6rs_text_dynamic_extension_tests tests/text_dynamic_extension.cpp)
  lo6rs_header_probe(lo6rs_text_dynamic_extension_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/text_dynamic_extension.cpp"
    "lo6rs/serialization/text_dynamic_extension.hpp" "" "")
  lo6rs_test(lo6rs_metadata_coverage_tests tests/metadata_coverage.cpp)
  lo6rs_header_probe(lo6rs_metadata_coverage_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/metadata_coverage.cpp"
    "lo6rs/serialization/metadata_coverage.hpp" "" "")
  lo6rs_test(lo6rs_supplementary_metadata_tests tests/supplementary_metadata.cpp)
  lo6rs_header_probe(lo6rs_supplementary_metadata_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/supplementary_metadata.cpp"
    "lo6rs/serialization/supplementary_metadata.hpp" "" "")
  lo6rs_test(lo6rs_reflected_record_layout_tests tests/reflected_record_layout.cpp)
  lo6rs_test(lo6rs_contextual_record_layout_tests tests/contextual_record_layout.cpp)
  lo6rs_test(lo6rs_external_record_schema_tests tests/external_record_schema.cpp)
  lo6rs_header_probe(lo6rs_external_record_schema_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/external_record_schema.cpp"
    "lo6rs/serialization/external_record_schema.hpp" "" "")
  lo6rs_test(lo6rs_reflected_array_layout_tests tests/reflected_array_layout.cpp)
  lo6rs_header_probe(lo6rs_reflected_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/reflected_record_layout.cpp"
    "lo6rs/serialization/record_layout.hpp" "" "")
  lo6rs_header_probe(lo6rs_reflected_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/record_binding.cpp"
    "lo6rs/serialization/record_binding.hpp" "" "")
  lo6rs_header_probe(lo6rs_reflected_record_layout_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/record_blob.cpp"
    "lo6rs/stream/record_blob.hpp" "" "")
  lo6rs_header_probe(lo6rs_serialization_modes_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/modes.cpp"
    "lo6rs/serialization/modes.hpp" "" "")
  lo6rs_test(lo6rs_reader_knowledge_tests tests/reader_knowledge.cpp)
  lo6rs_header_probe(lo6rs_reader_knowledge_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/knowledge.cpp"
    "lo6rs/stream/knowledge.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  # Pure stream/checksum fixtures share no reflected class registrations or
  # mutable provider state. Keep each historical CTest name and each probe.
  if(LO6RS_TEST_CONSOLIDATION)
    lo6rs_add_consolidated_cohort(lo6rs_consolidated_transform_tests consolidated-transform-test-driver.cpp
      lo6rs_consolidated_transform_dispatch_contract knowledge_checksum:knowledge_checksums
      region_checksum:region_checksums byte_transform:byte_transforms transform_framing)
  else()
    lo6rs_test(lo6rs_knowledge_checksum_tests tests/knowledge_checksums.cpp)
    lo6rs_test(lo6rs_region_checksum_tests tests/region_checksums.cpp)
    lo6rs_test(lo6rs_byte_transform_tests tests/byte_transforms.cpp)
    lo6rs_test(lo6rs_transform_framing_tests tests/transform_framing.cpp)
  endif()
  foreach(area knowledge_checksum region_checksum byte_transform transform_framing)
    if(LO6RS_TEST_CONSOLIDATION)
      set(${area}_probe_target lo6rs_consolidated_transform_tests)
    else()
      set(${area}_probe_target lo6rs_${area}_tests)
    endif()
  endforeach()
  lo6rs_header_probe(${region_checksum_probe_target}
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/region_checksums.cpp"
    "lo6rs/stream/region_checksums.hpp" "" "")
  lo6rs_header_probe(${byte_transform_probe_target}
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/byte_transforms.cpp"
    "lo6rs/stream/byte_transforms.hpp" "" "")
  foreach(component array_transforms checksum_fields byte_regions)
    lo6rs_header_probe(${transform_framing_probe_target}
      "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/${component}.cpp"
      "lo6rs/stream/${component}.hpp" "" "")
  endforeach()
  option(LO6RS_TEST_ZLIB_ADAPTER "Build tests for the optional zlib byte-transform adapter" OFF)
  if(LO6RS_TEST_ZLIB_ADAPTER)
    find_package(ZLIB REQUIRED)
    lo6rs_test(lo6rs_deflate_transform_tests tests/deflate_transform.cpp)
    target_link_libraries(lo6rs_deflate_transform_tests PRIVATE ZLIB::ZLIB)
    lo6rs_header_probe(lo6rs_deflate_transform_tests
      "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/deflate_transform.cpp"
      "lo6rs/stream/deflate_transform.hpp" "" "")
  endif()

  lo6rs_header_probe(${knowledge_checksum_probe_target}
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/checksums.cpp"
    "lo6rs/stream/checksums.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_wire_reconciliation_tests tests/wire_reconciliation.cpp)
  lo6rs_header_probe(lo6rs_wire_reconciliation_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_reconciliation.cpp"
    "lo6rs/stream/wire_reconciliation.hpp" "" "")
  lo6rs_test(lo6rs_wire_mixed_recording_tests tests/wire_mixed_recording.cpp)
  lo6rs_header_probe(lo6rs_wire_mixed_recording_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_mixed_recording.cpp"
    "lo6rs/stream/wire_mixed_recording.hpp" "" "")
  lo6rs_test(lo6rs_wire_mixed_message_tests tests/wire_mixed_messages.cpp)
  lo6rs_header_probe(lo6rs_wire_mixed_message_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_mixed_messages.cpp"
    "lo6rs/stream/wire_mixed_messages.hpp" "" "")
  lo6rs_test(lo6rs_wire_mixed_session_tests tests/wire_mixed_session.cpp)
  lo6rs_header_probe(lo6rs_wire_mixed_session_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_mixed_session.cpp"
    "lo6rs/stream/wire_mixed_session.hpp" "" "")
  lo6rs_test(lo6rs_wire_reconciled_classes_tests tests/wire_reconciled_classes.cpp)
  lo6rs_test(lo6rs_wire_reconciliation_session_tests tests/wire_reconciliation_session.cpp)
  lo6rs_header_probe(lo6rs_wire_reconciliation_session_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_reconciliation_session.cpp"
    "lo6rs/stream/wire_reconciliation_session.hpp" "" "")
  lo6rs_test(lo6rs_wire_reconciliation_message_tests tests/wire_reconciliation_messages.cpp)
  lo6rs_header_probe(lo6rs_wire_reconciliation_message_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_reconciliation_messages.cpp"
    "lo6rs/stream/wire_reconciliation_messages.hpp" "" "")
  lo6rs_test(lo6rs_wire_reconciliation_capture_tests tests/wire_reconciliation_capture.cpp)
  lo6rs_header_probe(lo6rs_wire_reconciliation_capture_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_reconciliation_capture.cpp"
    "lo6rs/stream/wire_reconciliation_capture.hpp" "" "")
  lo6rs_test(lo6rs_wire_dictionary_tests tests/wire_dictionary.cpp)
  lo6rs_header_probe(lo6rs_wire_dictionary_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_dictionary.cpp"
    "lo6rs/stream/wire_dictionary.hpp" "" "")
  lo6rs_test(lo6rs_wire_message_tests tests/wire_messages.cpp)
  lo6rs_header_probe(lo6rs_wire_message_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_messages.cpp"
    "lo6rs/stream/wire_messages.hpp" "" "")
  lo6rs_test(lo6rs_wire_class_dictionary_tests tests/wire_class_dictionary.cpp)
  lo6rs_header_probe(lo6rs_wire_class_dictionary_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_class_dictionary.cpp"
    "lo6rs/stream/wire_class_dictionary.hpp" "" "")
  lo6rs_test(lo6rs_wire_session_tests tests/wire_session.cpp)
  lo6rs_header_probe(lo6rs_wire_session_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_session.cpp"
    "lo6rs/stream/wire_session.hpp" "" "")
  lo6rs_test(lo6rs_wire_capture_tests tests/wire_capture.cpp)
  lo6rs_header_probe(lo6rs_wire_capture_tests
    "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/wire_capture.cpp"
    "lo6rs/stream/wire_capture.hpp" "" "")
  lo6rs_test(lo6rs_schema_fingerprint_tests tests/schema_fingerprints.cpp)
  lo6rs_header_probe(lo6rs_schema_fingerprint_tests
    "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/schema_fingerprints.cpp"
    "lo6rs/binary/schema_fingerprints.hpp" "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n" "")
  lo6rs_test(lo6rs_physical_profiles_tests tests/physical_profiles.cpp)
  lo6rs_header_probe(lo6rs_physical_profiles_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/physical_profiles.cpp"
    "lo6rs/physical_profiles.hpp" "" "")
  lo6rs_header_probe(lo6rs_physical_profiles_tests
    "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/physical_declarations.cpp"
    "lo6rs/physical/declarations.hpp" "" "static_assert(sizeof(lo6rs::serialization::CParameterizedPhysicalProfile) > 0);\n")
  lo6rs_test(lo6rs_runtime_dispatch_tests tests/runtime_dispatch.cpp)
  set_tests_properties(lo6rs_runtime_dispatch_tests PROPERTIES TIMEOUT 60)
  lo6rs_test(lo6rs_javascript_bridge_tests tests/javascript_bridge.cpp)
  lo6rs_test(lo6rs_generated_bridges_tests tests/generated_bridges.cpp)
  lo6rs_test(lo6rs_native_cast_reflection_tests tests/native_cast_reflection.cpp)
  # The existing full reflection regression doubles as a no-RTTI core gate
  # for the qualified standard-any GNU/Clang configurations; no duplicate job.
  if(NOT MSVC AND NOT lo6rs_use_boost_any)
    target_compile_options(lo6rs_native_cast_reflection_tests PRIVATE -fno-rtti)
  endif()
  # Reflection descriptors can be included independently; value/storage-only
  # contracts must not instantiate native object definitions or class registration.
  foreach(component type type_capabilities type_capability_bindings native_type scalar_types dynamic_properties object_base generic_properties object object_view
      reference_codecs object_references native_pointer array sequence associative optional variant
      enumeration property method_parameters method compatibility bridge_contract class_info
      registry unknown_object macros)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/${component}.cpp")
    set(guard "")
    if(component MATCHES "^(type|type_capabilities|type_capability_bindings|dynamic_properties|object_base|generic_properties|object|object_view|bridge_contract)$")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    set(check "")
    if(component STREQUAL "type_capabilities")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    elseif(component MATCHES "^(type|type_capability_bindings|native_type|scalar_types|dynamic_properties|object_base|native_pointer|array|sequence|associative|optional|variant|enumeration)$")
      # CType now derives from the lightweight object base. The value-only
      # boundary is the absence of CClassInfo/registry and metadata-provider use.
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    if(component STREQUAL "object_base")
      # CError derives from CObject. Keep diagnostic and recovered
      # definition types incomplete at the object base boundary.
      string(APPEND check "namespace lo6rs::serialization { struct CError; }\nstatic_assert(!Complete<lo6rs::serialization::CError>);\nstatic_assert(!Complete<lo6rs::CUnknownClass>);\nstatic_assert(!Complete<lo6rs::CUnknownPropertySet>);\n")
    endif()
    lo6rs_header_probe(lo6rs_generated_bridges_tests "${probe}" "lo6rs/reflection/${component}.hpp" "${guard}" "${check}")
  endforeach()
  lo6rs_test(lo6rs_reflection_value_layout_tests tests/reflection_value_layout.cpp)
  lo6rs_test(lo6rs_generated_placeholder_link tests/build_contracts/missing_placeholder.cpp)
  lo6rs_test(lo6rs_serialization_fuzz_smoke tests/serialization_fuzz.cpp)
  # Small independent regression families follow a one-file/one-test convention.
  foreach(area types type_capabilities semantic_expansion fallback_values self_reflection schema_definitions variant_types associative virtual_maps images geometric_values legacy_geometry reflected_polygon dynamic_properties methods
      semantic_defaults property_constraints lists virtual_lists catalog_retention editor editor_backend_fixture scripting scripting_extensions native_boundary compatibility asset_context asset_catalogs contextual_overrides
      formats graph composition metadata list_editing catalogs resource_properties smart_objects
      editor_overrides editor_presentation unknown unknown_classes localization class_catalog
      catalog_graph resource_collections reflected_catalog catalog_loading catalog_candidates
      serialization_limits unknown_inference unknown_definitions sparse_cycles editor_navigation
      editor_collections graph_mutations catalog_mutations cross_catalog_loading editor_transactions
      static_enum address_identity resource_identity filesystem_catalog name_validation
      graph_rollback)
    if(NOT LO6RS_TEST_CONSOLIDATION OR NOT area IN_LIST lo6rs_consolidated_areas)
      lo6rs_test(lo6rs_${area}_tests tests/${area}.cpp)
    endif()
  endforeach()
  if(LO6RS_TEST_CONSOLIDATION)
    lo6rs_add_consolidated_tests()
  endif()
  # Historical geometry adapters are example-owned, not installed public headers.
  foreach(area geometric_values legacy_geometry metadata_coverage property_constraints)
    target_include_directories(lo6rs_${area}_tests PRIVATE examples/support)
  endforeach()
  lo6rs_header_probe(lo6rs_legacy_geometry_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/legacy_geometry.cpp"
    "lo6rs_example/legacy_geometry.hpp" "" "")
  lo6rs_header_probe(lo6rs_reflected_polygon_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/polygon.cpp"
    "lo6rs/polygon.hpp" "" "static_assert(std::derived_from<lo6rs::CPolygon<std::int32_t>, lo6rs::CObject>);\n")
  lo6rs_header_probe(lo6rs_geometric_values_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/color.cpp"
    "lo6rs/color.hpp" "" "static_assert(std::derived_from<lo6rs::CColor, lo6rs::CObject>);\n")
  lo6rs_header_probe(lo6rs_geometric_values_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/point.cpp"
    "lo6rs/point.hpp" "" "static_assert(std::derived_from<lo6rs::CPoint<std::int32_t>, lo6rs::CObject>);\n")
  lo6rs_header_probe(lo6rs_geometric_values_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/reflected_geometry.cpp"
    "lo6rs/reflected_geometry.hpp" "" "static_assert(std::derived_from<lo6rs::CLine<std::int32_t>, lo6rs::CObject>);\n")
  lo6rs_header_probe(lo6rs_images_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/byte_buffer.cpp"
    "lo6rs/byte_buffer.hpp" "" "")
  lo6rs_header_probe(lo6rs_images_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/no_core_image.cpp"
    "lo6rs/lo6rs.hpp" "" "namespace lo6rs { struct CImage; }\ntemplate<class T> concept CompleteImageProbe = requires { sizeof(T); };\nstatic_assert(!CompleteImageProbe<lo6rs::CImage>);\n")
  lo6rs_test(lo6rs_events_tests tests/events.cpp)
  lo6rs_header_probe(lo6rs_events_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/event.cpp"
    "lo6rs/event.hpp" "" "")
  lo6rs_test(lo6rs_text_schema_configuration_tests tests/text_schema_configuration.cpp)
  lo6rs_header_probe(lo6rs_text_schema_configuration_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/text_schema_configuration.cpp"
    "lo6rs/text_schema_configuration.hpp" ""
    "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::detail::CSelfReflectionBuilder>);\n")
  lo6rs_header_probe(lo6rs_self_reflection_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/descriptor_cast.cpp"
    "lo6rs/reflection/descriptor_cast.hpp" ""
    "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::detail::CSelfReflectionBuilder>);\n")
  lo6rs_header_probe(lo6rs_self_reflection_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/self_reflection.cpp"
    "lo6rs/self_reflection.hpp" "" "")
  lo6rs_header_probe(lo6rs_schema_definitions_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/schema_definitions.cpp"
    "lo6rs/schema_definitions.hpp" ""
    "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::detail::CSelfReflectionBuilder>);\n")
  lo6rs_header_probe(lo6rs_schema_definitions_tests
    "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/text_runtime_schema.cpp"
    "lo6rs/text_runtime_schema.hpp" ""
    "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::detail::CSelfReflectionBuilder>);\n")
  # Engine-neutral value vocabulary and numeric conversion do not need the
  # configured format inventory; other scripting components are standalone too.
  foreach(component value detail/object_bindings detail/numeric_conversion detail/value_conversion detail/method_resolution session native_boundary)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/scripting-header-tests/${component}.cpp")
    set(guard "")
    if(NOT component STREQUAL "session" AND NOT component STREQUAL "native_boundary"
        AND NOT component STREQUAL "detail/method_resolution")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    set(check "")
    if(component STREQUAL "value")
      set(check "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    elseif(component STREQUAL "detail/numeric_conversion")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    lo6rs_header_probe(lo6rs_scripting_tests "${probe}" "lo6rs/scripting/${component}.hpp" "${guard}" "${check}")
  endforeach()
  set(list_probe_target lo6rs_virtual_lists_tests)
  set(map_probe_target lo6rs_virtual_maps_tests)
  if(LO6RS_TEST_CONSOLIDATION)
    set(list_probe_target lo6rs_consolidated_container_tests)
    set(map_probe_target lo6rs_consolidated_container_tests)
  endif()
  foreach(component virtual_list positional_list positional_type)
    set(guard "")
    set(check "")
    if(component STREQUAL "virtual_list")
      set(guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
      set(check "namespace lo6rs { class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    lo6rs_header_probe(${list_probe_target}
      "${CMAKE_CURRENT_BINARY_DIR}/resource-header-tests/lists/${component}.cpp"
      "lo6rs/lists/${component}.hpp" "${guard}" "${check}")
  endforeach()
  foreach(component virtual_map map map_type)
    lo6rs_header_probe(${map_probe_target}
      "${CMAKE_CURRENT_BINARY_DIR}/resource-header-tests/maps/${component}.cpp"
      "lo6rs/maps/${component}.hpp" "" "")
  endforeach()
  # Narrow list/resource headers must be independently includable.
  foreach(component lists/base lists/index lists/item_type lists/registry lists/value_list
      resources/basic_list resources/borrow resources/class_catalog resources/index
      resources/index_codec resources/index_type resources/list resources/macros
      resources/master resources/policies resources/detail/operations
      resources/detail/name_directory resources/detail/cycle_collection)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/resource-header-tests/${component}.cpp")
    set(guard "")
    set(check "")
    if(component MATCHES "^(lists/(base|index)|resources/(borrow|index|index_codec|list|policies|detail/.*))$")
      set(guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
      # Catalog contracts that use CType now see its lightweight CObject
      # base, but must still avoid class registration and the codec inventory.
      if(component MATCHES "^(lists/base|resources/(index|index_codec|list|detail/(operations|cycle_collection)))$")
        set(check "namespace lo6rs { class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      else()
        set(check "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(Complete<lo6rs::CObject>);\nstatic_assert(Complete<lo6rs::CError>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
      endif()
    endif()
    lo6rs_header_probe(lo6rs_catalogs_tests "${probe}" "lo6rs/${component}.hpp" "${guard}" "${check}")
  endforeach()
  # Public editor entry points are independently includable. Backend declarations
  # must not import reflection or the application's configured format inventory.
  foreach(component backend registry session command_model stream_backend)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/editor-header-tests/${component}.cpp")
    set(guard "")
    set(check "")
    if(component STREQUAL "backend")
      set(guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
      set(check "namespace lo6rs { class CObject; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::editor::CSession>);\n")
    elseif(component STREQUAL "registry")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::editor::CSession>);\n")
    elseif(component STREQUAL "session")
      set(check "namespace lo6rs::editor { class CCommandModel; class CStreamBackend; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::editor::CCommandModel>);\nstatic_assert(!Complete<lo6rs::editor::CStreamBackend>);\n")
    endif()
    lo6rs_header_probe(lo6rs_editor_tests "${probe}" "lo6rs/editor/${component}.hpp" "${guard}" "${check}")
  endforeach()
  add_executable(lo6rs_runtime_classes_tests tests/runtime_classes.cpp)
  target_link_libraries(lo6rs_runtime_classes_tests PRIVATE lo6rs)
  lo6rs_enable_warnings(lo6rs_runtime_classes_tests)
  add_test(NAME lo6rs_runtime_classes_tests COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:lo6rs_runtime_classes_tests>"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-class-fixtures"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_classes.cmake)
  target_compile_definitions(lo6rs_localization_tests PRIVATE LO6RS_COLLECT_LOCALIZATION=1)
  target_compile_definitions(lo6rs_fallback_values_tests PRIVATE LO6RS_COLLECT_LOCALIZATION=1)
  target_compile_definitions(lo6rs_filesystem_catalog_tests PRIVATE LO6RS_COLLECT_LOCALIZATION=1)
endif()
if(LO6RS_BUILD_FUZZER)
  if(NOT lo6rs_standalone OR NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "LO6RS_BUILD_FUZZER requires standalone Clang with libFuzzer")
  endif()
  add_executable(lo6rs_serialization_fuzzer tests/serialization_fuzz.cpp)
  target_link_libraries(lo6rs_serialization_fuzzer PRIVATE lo6rs)
  target_compile_definitions(lo6rs_serialization_fuzzer PRIVATE LO6RS_LIBFUZZER=1)
  # A UBSan diagnostic must fail qualification, not merely print a warning.
  target_compile_options(lo6rs_serialization_fuzzer PRIVATE -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
  target_link_options(lo6rs_serialization_fuzzer PRIVATE -fsanitize=fuzzer,address,undefined)
endif()
