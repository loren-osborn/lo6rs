cmake_minimum_required(VERSION 3.20)
project(lo6rs VERSION 0.1.0 LANGUAGES CXX)
# Source consumers should not inherit our standalone test/example defaults.
set(lo6rs_standalone OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
  set(lo6rs_standalone ON)
  include(CTest)
endif()
option(LO6RS_BUILD_TESTS "Build LO6RS's own tests" ${lo6rs_standalone})
set(lo6rs_testing OFF)
if(LO6RS_BUILD_TESTS AND (BUILD_TESTING OR NOT lo6rs_standalone))
  set(lo6rs_testing ON)
endif()
set(lo6rs_install_default ${lo6rs_standalone})
if(lo6rs_testing)
  set(lo6rs_install_default ON)
endif()
option(LO6RS_INSTALL "Install the header-only core package" ${lo6rs_install_default})
if(lo6rs_testing AND NOT LO6RS_INSTALL)
  message(FATAL_ERROR "LO6RS tests include the installed-package contract; enable LO6RS_INSTALL")
endif()
if(lo6rs_standalone)
  include(cmake/lo6rs-formatting.cmake)
  include(cmake/lo6rs-doxygen.cmake)
endif()
add_library(lo6rs INTERFACE)
target_include_directories(lo6rs INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(lo6rs INTERFACE cxx_std_20)
# Backend selection is program-wide: propagate it through the public target
# and through the installed package, not through individual test flags.
set(LO6RS_ANY_BACKEND AUTO CACHE STRING "Type-erased value backend (AUTO, STD, BOOST)")
set_property(CACHE LO6RS_ANY_BACKEND PROPERTY STRINGS AUTO STD BOOST)
set(lo6rs_any_backend "${LO6RS_ANY_BACKEND}")
if(lo6rs_any_backend STREQUAL "AUTO")
  if(MSVC)
    set(lo6rs_any_backend BOOST)
  else()
    set(lo6rs_any_backend STD)
  endif()
endif()
set(lo6rs_use_boost_any OFF)
if(lo6rs_any_backend STREQUAL "BOOST")
  find_package(Boost 1.83 CONFIG REQUIRED)
  target_link_libraries(lo6rs INTERFACE Boost::headers)
  target_compile_definitions(lo6rs INTERFACE LO6RS_USE_BOOST_ANY=1)
  set(lo6rs_use_boost_any ON)
elseif(lo6rs_any_backend STREQUAL "STD")
  target_compile_definitions(lo6rs INTERFACE LO6RS_USE_BOOST_ANY=0)
else()
  message(FATAL_ERROR "LO6RS_ANY_BACKEND must be AUTO, STD or BOOST")
endif()
message(STATUS "LO6RS any backend: ${lo6rs_any_backend}")
option(LO6RS_COLLECT_LOCALIZATION "Collect translation source strings in editor builds" OFF)
if(LO6RS_COLLECT_LOCALIZATION)
  target_compile_definitions(lo6rs INTERFACE LO6RS_COLLECT_LOCALIZATION=1)
endif()
add_library(lo6rs::core ALIAS lo6rs)
option(LO6RS_ENABLE_COVERAGE "Instrument standalone GCC builds for gcov" OFF)
if(LO6RS_ENABLE_COVERAGE)
  if(NOT lo6rs_standalone OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    message(FATAL_ERROR "LO6RS_ENABLE_COVERAGE requires a standalone GCC build")
  endif()
  # Directory-local flags do not become part of the installed public target.
  add_compile_options(--coverage -O0 -g)
  add_link_options(--coverage)
endif()
option(LO6RS_BUILD_FUZZER "Build optional Clang libFuzzer serialization target" OFF)

# The header-only core is independently consumable. Optional SDK adapters
# remain source-built until their package dependency contracts are defined.
if(LO6RS_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  target_include_directories(lo6rs INTERFACE "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  set_target_properties(lo6rs PROPERTIES EXPORT_NAME core)
  set(lo6rs_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/lo6rs")
  configure_package_config_file(cmake/lo6rs-config.cmake.in "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config.cmake" INSTALL_DESTINATION "${lo6rs_package_dir}")
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config-version.cmake" VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
  install(TARGETS lo6rs EXPORT lo6rsTargets)
  install(DIRECTORY include/lo6rs DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")
  install(EXPORT lo6rsTargets NAMESPACE lo6rs:: FILE lo6rs-targets.cmake DESTINATION "${lo6rs_package_dir}")
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config.cmake" "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-config-version.cmake" DESTINATION "${lo6rs_package_dir}")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/lo6rs")
endif()
function(lo6rs_test name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE lo6rs)
  if(MSVC)
    target_compile_options(${name} PRIVATE /W4)
  else()
    target_compile_options(${name} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME ${name} COMMAND ${name})
endfunction()
# Batch scoped, independent behavioral cases to avoid repeated process startup.
# Opt into individual CTest names for focused debugging or process isolation.
option(LO6RS_ISOLATED_CONTRACTS "Register each behavioral contract as a separate CTest entry" OFF)
function(lo6rs_contract_suite suite)
  set(source "${CMAKE_CURRENT_SOURCE_DIR}/tests/contracts/${suite}.cpp")
  set(target lo6rs_contract_${suite})
  add_executable(${target} "${source}")
  target_link_libraries(${target} PRIVATE lo6rs)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4)
  else()
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${source}")
  file(READ "${source}" contents)
  string(REGEX MATCHALL "
[ \t]*(LO6RS_TEST_CASE|LO6RS_TEST_FORMAT_CASE)[ \t]*\\([ \t]*[A-Za-z0-9_]+[ \t]*," cases "${contents}")
  set(batch)
  foreach(line IN LISTS cases)
    string(STRIP "${line}" line)
    string(REGEX REPLACE "^(LO6RS_TEST_CASE|LO6RS_TEST_FORMAT_CASE)[ \t]*\\([ \t]*([A-Za-z0-9_]+)[ \t]*,.*" "\\2" name "${line}")
    if(line MATCHES "^LO6RS_TEST_FORMAT_CASE")
      foreach(format text binary wire)
        if(LO6RS_ISOLATED_CONTRACTS)
          add_test(NAME contract.${suite}.${name}.${format} COMMAND ${target} ${name}.${format})
        endif()
        list(APPEND batch ${name}.${format})
      endforeach()
    else()
      if(LO6RS_ISOLATED_CONTRACTS)
        add_test(NAME contract.${suite}.${name} COMMAND ${target} ${name})
      endif()
      list(APPEND batch ${name})
    endif()
  endforeach()
  if(NOT LO6RS_ISOLATED_CONTRACTS)
    add_test(NAME contract.${suite} COMMAND ${target} ${batch})
  endif()
endfunction()
if(lo6rs_testing)
  lo6rs_contract_suite(codec)
  lo6rs_contract_suite(catalog)
  lo6rs_contract_suite(object)
  lo6rs_contract_suite(presentation)
endif()
if(lo6rs_testing)
  lo6rs_test(lo6rs_tests tests/main.cpp)
  lo6rs_test(lo6rs_configured_binary_tests tests/configured_binary.cpp)
  target_sources(lo6rs_configured_binary_tests PRIVATE
    tests/configured_binary/bounded_recovery.cpp
    tests/configured_binary/composition.cpp
    tests/configured_binary/dynamic_properties.cpp
    tests/configured_binary/field_recovery.cpp
    tests/configured_binary/fixture.cpp
    tests/configured_binary/headers.cpp
    tests/configured_binary/schema.cpp
    tests/configured_binary/validation.cpp)
  lo6rs_test(lo6rs_binary_string_dictionary_tests tests/binary_string_dictionary.cpp)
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
  foreach(component boundaries dictionary indices collections sections strings integers fields framed_values graph_envelopes values)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/stream-header-tests/${component}.cpp")
    # Only graph envelopes need the configured format inventory. A deliberately
    # missing configuration detects accidental registry dependencies elsewhere.
    set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    if(component STREQUAL "graph_envelopes")
      set(registry_guard "")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${registry_guard}#include <lo6rs/stream/${component}.hpp>\n#include <lo6rs/stream/${component}.hpp>\n")
    target_sources(lo6rs_stream_components_tests PRIVATE "${probe}")
  endforeach()
  # Native format headers must be independently includable without selecting a
  # document's ConfiguredFormats, except for the registry and graph table.
  foreach(component contracts opaque sessions context byte_io numbers text_evidence legacy_text text binary descriptor sequence value_codecs collection_codecs identity envelope factory associative registry graph_table)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/format-header-tests/${component}.cpp")
    set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    if(component STREQUAL "registry" OR component STREQUAL "graph_table")
      set(registry_guard "")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${registry_guard}#include <lo6rs/formats/${component}.hpp>\n#include <lo6rs/formats/${component}.hpp>\n")
    target_sources(lo6rs_stream_components_tests PRIVATE "${probe}")
  endforeach()
  # Each Binary responsibility can be included without relying on umbrella order.
  foreach(component policies layouts header configuration plan io type_description recovery string_dictionary class_dictionary session document_transport document)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/binary-header-tests/${component}.cpp")
    set(registry_guard "")
    if(component MATCHES "^(policies|layouts|header|io|string_dictionary)$")
      set(registry_guard "#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    # The physical layer may select a format inventory, but must not depend on
    # native object definitions or reflection.
    set(reflection_guard "")
    if(component MATCHES "^(policies|layouts|header|configuration|plan|io|string_dictionary|document_transport)$")
      set(reflection_guard "namespace lo6rs { class CObject; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${registry_guard}#include <lo6rs/binary/${component}.hpp>\n#include <lo6rs/binary/${component}.hpp>\n${reflection_guard}")
    target_sources(lo6rs_configured_binary_tests PRIVATE "${probe}")
  endforeach()
  # Each reflected serialization responsibility can be included independently.
  foreach(component field_selection generic_values generic_edits dynamic_fields object_write recovery_candidates recovered_metadata population read_options object_read inline_objects)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/serialization-header-tests/${component}.cpp")
    file(GENERATE OUTPUT "${probe}" CONTENT "#include <lo6rs/serialization/${component}.hpp>\n#include <lo6rs/serialization/${component}.hpp>\n")
    target_sources(lo6rs_configured_binary_tests PRIVATE "${probe}")
  endforeach()
  lo6rs_test(lo6rs_stream_field_contract_tests tests/stream_field_contract.cpp)
  lo6rs_test(lo6rs_promoted_edit_tests tests/promoted_edit.cpp)
  lo6rs_test(lo6rs_stream_profiles_tests tests/stream_profiles.cpp)
  lo6rs_test(lo6rs_runtime_dispatch_tests tests/runtime_dispatch.cpp)
  set_tests_properties(lo6rs_runtime_dispatch_tests PROPERTIES TIMEOUT 60)
  lo6rs_test(lo6rs_javascript_bridge_tests tests/javascript_bridge.cpp)
  lo6rs_test(lo6rs_generated_bridges_tests tests/generated_bridges.cpp)
  # Reflection descriptors can be included independently; value/storage-only
  # contracts must not instantiate native object definitions or class registration.
  foreach(component type native_type scalar_types dynamic_properties object object_view reference_codecs object_references native_pointer array sequence associative optional enumeration property method_parameters method compatibility bridge_contract class_info registry unknown_object macros)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/reflection-header-tests/${component}.cpp")
    set(guard "")
    if(component MATCHES "^(type|dynamic_properties|object|object_view|bridge_contract)$")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    set(check "")
    if(component MATCHES "^(type|native_type|scalar_types|dynamic_properties|native_pointer|array|sequence|associative|optional|enumeration)$")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${guard}#include <lo6rs/reflection/${component}.hpp>\n#include <lo6rs/reflection/${component}.hpp>\n${check}")
    target_sources(lo6rs_generated_bridges_tests PRIVATE "${probe}")
  endforeach()
  lo6rs_test(lo6rs_reflection_value_layout_tests tests/reflection_value_layout.cpp)
  lo6rs_test(lo6rs_generated_placeholder_link tests/build_contracts/missing_placeholder.cpp)
  lo6rs_test(lo6rs_serialization_fuzz_smoke tests/serialization_fuzz.cpp)
  foreach(area types associative images geometric_values dynamic_properties methods semantic_defaults lists catalog_retention editor scripting scripting_extensions compatibility formats graph composition metadata list_editing catalogs resource_properties smart_objects editor_overrides editor_presentation unknown unknown_classes localization class_catalog catalog_graph resource_collections reflected_catalog catalog_loading catalog_candidates serialization_limits unknown_inference unknown_definitions sparse_cycles editor_navigation editor_collections graph_mutations catalog_mutations cross_catalog_loading editor_transactions static_enum address_identity resource_identity filesystem_catalog name_validation graph_rollback)
    lo6rs_test(lo6rs_${area}_tests tests/${area}.cpp)
  endforeach()
  # Engine-neutral value vocabulary and numeric conversion do not need the
  # configured format inventory; other scripting components are standalone too.
  foreach(component value detail/object_bindings detail/numeric_conversion detail/value_conversion session)
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/scripting-header-tests/${component}.cpp")
    set(guard "")
    if(NOT component STREQUAL "session")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    set(check "")
    if(component MATCHES "^(value|detail/numeric_conversion)$")
      set(check "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${guard}#include <lo6rs/scripting/${component}.hpp>\n#include <lo6rs/scripting/${component}.hpp>\n${check}")
    target_sources(lo6rs_scripting_tests PRIVATE "${probe}")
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
      set(check "namespace lo6rs { class CObject; class CClassInfo; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\nstatic_assert(!Complete<lo6rs::CClassInfo>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${guard}#include <lo6rs/${component}.hpp>\n#include <lo6rs/${component}.hpp>\n${check}")
    target_sources(lo6rs_catalogs_tests PRIVATE "${probe}")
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
      set(check "namespace lo6rs::editor { class CommandModel; class StreamBackend; }\ntemplate<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::editor::CommandModel>);\nstatic_assert(!Complete<lo6rs::editor::StreamBackend>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${guard}#include <lo6rs/editor/${component}.hpp>\n#include <lo6rs/editor/${component}.hpp>\n${check}")
    target_sources(lo6rs_editor_tests PRIVATE "${probe}")
  endforeach()
  add_executable(lo6rs_runtime_classes_tests tests/runtime_classes.cpp)
  target_link_libraries(lo6rs_runtime_classes_tests PRIVATE lo6rs)
  if(MSVC)
    target_compile_options(lo6rs_runtime_classes_tests PRIVATE /W4)
  else()
    target_compile_options(lo6rs_runtime_classes_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME lo6rs_runtime_classes_tests COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:lo6rs_runtime_classes_tests>"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-class-fixtures"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_classes.cmake)
  target_compile_definitions(lo6rs_localization_tests PRIVATE LO6RS_COLLECT_LOCALIZATION=1)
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
# Request flags remain cache preferences; target existence is actual availability.
# Embedded applications retain fail-fast behavior unless they explicitly opt out.
set(lo6rs_require_engines_default ON)
if(lo6rs_standalone)
  set(lo6rs_require_engines_default OFF)
endif()
option(LO6RS_REQUIRE_SCRIPT_ENGINES "Fail configuration if a requested scripting engine is unavailable" ${lo6rs_require_engines_default})
# Standalone development discovers optional SDKs automatically. Embedded
# consumers remain core-only unless they explicitly choose an adapter.
set(lo6rs_engine_default OFF)
if(lo6rs_standalone OR lo6rs_testing)
  set(lo6rs_engine_default AUTO)
endif()
function(lo6rs_engine_option engine description)
  string(TOUPPER "${engine}" upper)
  set(flag "LO6RS_WITH_${upper}")
  if(NOT DEFINED ${flag})
    set(${flag} "${lo6rs_engine_default}" CACHE STRING "${description} (AUTO, ON, OFF)")
  endif()
  if(DEFINED CACHE{${flag}})
    # Existing BOOL caches retain their explicit values; expose AUTO in GUIs.
    set_property(CACHE ${flag} PROPERTY TYPE STRING)
    set_property(CACHE ${flag} PROPERTY STRINGS AUTO ON OFF)
  endif()
  string(TOUPPER "${${flag}}" mode)
  if(mode MATCHES "^(1|TRUE|YES|Y)$")
    set(mode ON)
  elseif(mode MATCHES "^(0|FALSE|NO|N|)$")
    set(mode OFF)
  endif()
  if(NOT mode MATCHES "^(AUTO|ON|OFF)$")
    message(FATAL_ERROR "${flag} must be AUTO, ON or OFF (got '${${flag}}')")
  endif()
  set(lo6rs_${engine}_mode "${mode}" PARENT_SCOPE)
endfunction()
lo6rs_engine_option(duktape "Build the optional embedded Duktape adapter")
lo6rs_engine_option(node "Build the optional Node-hosted V8 adapter (Linux/macOS)")
lo6rs_engine_option(lua "Build the experimental embedded Lua 5.4 adapter")
lo6rs_engine_option(physfs "Build the optional PhysicsFS archive adapter")
# Homebrew versioned kegs need not be linked into the common prefix. Query
# the local brew installation without installing or upgrading anything.
set(lo6rs_brew_prefix "")
if(APPLE AND NOT CMAKE_CROSSCOMPILING AND
    (NOT lo6rs_duktape_mode STREQUAL "OFF" OR NOT lo6rs_node_mode STREQUAL "OFF" OR NOT lo6rs_lua_mode STREQUAL "OFF" OR NOT lo6rs_physfs_mode STREQUAL "OFF"))
  find_program(LO6RS_BREW_EXECUTABLE brew)
  if(LO6RS_BREW_EXECUTABLE)
    execute_process(COMMAND "${LO6RS_BREW_EXECUTABLE}" --prefix
      RESULT_VARIABLE brew_result OUTPUT_VARIABLE brew_prefix
      OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
    if(brew_result STREQUAL "0" AND IS_ABSOLUTE "${brew_prefix}" AND IS_DIRECTORY "${brew_prefix}")
      set(lo6rs_brew_prefix "${brew_prefix}")
    endif()
  endif()
endif()
function(lo6rs_brew_keg formula output)
  set(prefix "")
  if(lo6rs_brew_prefix AND IS_DIRECTORY "${lo6rs_brew_prefix}/opt/${formula}")
    set(prefix "${lo6rs_brew_prefix}/opt/${formula}")
  endif()
  set(${output} "${prefix}" PARENT_SCOPE)
endfunction()
# A single source of actionable diagnostics for configure, strict errors and
# skipped tests. Installation alone never overrides an explicit OFF choice.
set(lo6rs_duktape_help "If needed, install Duktape development headers and library (macOS: brew install duktape; Debian/Ubuntu: apt install duktape-dev). For nonstandard paths, set -DCMAKE_PREFIX_PATH or -DDUKTAPE_INCLUDE_DIR and -DDUKTAPE_LIBRARY.")
set(lo6rs_node_help "If needed, install Node with matching Node-API headers (macOS: brew install node; Debian/Ubuntu: apt install nodejs libnode-dev). Node supplies V8 and must support Node-API 8 or later on Linux/macOS. For nonstandard paths, set -DLO6RS_NODE_EXECUTABLE and -DLO6RS_NODE_INCLUDE_DIR.")
set(lo6rs_lua_help "If needed, install the Lua 5.4 development SDK (macOS: brew install lua@5.4; Debian/Ubuntu: apt install liblua5.4-dev). If automatic Homebrew discovery needs help, set -DCMAKE_PREFIX_PATH=\"$(brew --prefix lua@5.4)\" rather than relinking Lua. For nonstandard paths, set -DLUA_INCLUDE_DIR and -DLUA_LIBRARY.")
function(lo6rs_engine_diagnostic engine result)
  string(TOUPPER "${engine}" flag)
  if(lo6rs_${engine}_mode STREQUAL "OFF")
    set(action "Reconfigure with -DLO6RS_WITH_${flag}=AUTO or -DLO6RS_WITH_${flag}=ON.")
  else()
    set(action "After installing the SDK, reconfigure (AUTO probes automatically); -DLO6RS_WITH_${flag}=ON explicitly requests this adapter.")
  endif()
  set(${result} "${lo6rs_${engine}_reason}. ${action} ${lo6rs_${engine}_help}" PARENT_SCOPE)
endfunction()
function(lo6rs_engine_unavailable engine display_name)
  lo6rs_engine_diagnostic(${engine} diagnostic)
  if(LO6RS_REQUIRE_SCRIPT_ENGINES AND lo6rs_${engine}_mode STREQUAL "ON")
    message(FATAL_ERROR "${display_name} unavailable: ${diagnostic}")
  endif()
  message(STATUS "${display_name} unavailable: ${lo6rs_${engine}_reason}; dependent tests will skip")
endfunction()
function(lo6rs_skipped_test name)
  set(diagnostics "LO6RS_SKIP: ${name} requires unavailable scripting adapters.")
  foreach(engine IN LISTS ARGN)
    if(lo6rs_${engine}_reason)
      lo6rs_engine_diagnostic(${engine} diagnostic)
      string(APPEND diagnostics "\n  ${diagnostic}")
    endif()
  endforeach()
  string(APPEND diagnostics "\n  Rebuild and rerun CTest after reconfiguring (see docs/build.md).")
  # Only this dedicated command can emit the skip marker. Real test failures
  # are never converted to skips by matching their diagnostic output.
  add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -E echo "${diagnostics}")
  set_tests_properties(${name} PROPERTIES SKIP_REGULAR_EXPRESSION "LO6RS_SKIP:" LABELS "optional-scripting")
endfunction()
option(LO6RS_DUKTAPE_DEBIAN_ABI "Use the minimal Duktape 2.7 Debian ABI declarations when headers are absent" OFF)
set(lo6rs_duktape_reason "Duktape disabled (LO6RS_WITH_DUKTAPE=OFF)")
if(NOT lo6rs_duktape_mode STREQUAL "OFF")
  lo6rs_brew_keg(duktape duktape_prefix)
  find_path(DUKTAPE_INCLUDE_DIR duktape.h HINTS ${duktape_prefix} PATH_SUFFIXES include)
  find_library(DUKTAPE_LIBRARY NAMES duktape libduktape.so.207 HINTS ${duktape_prefix} PATH_SUFFIXES lib)
  set(lo6rs_duktape_abi OFF)
  if(LO6RS_DUKTAPE_DEBIAN_ABI AND CMAKE_SYSTEM_NAME STREQUAL "Linux" AND DUKTAPE_LIBRARY MATCHES "libduktape.so.207$")
    set(lo6rs_duktape_abi ON)
  endif()
  if(NOT EXISTS "${DUKTAPE_LIBRARY}")
    set(lo6rs_duktape_reason "Duktape library not found")
  elseif(NOT EXISTS "${DUKTAPE_INCLUDE_DIR}/duktape.h" AND NOT lo6rs_duktape_abi)
    set(lo6rs_duktape_reason "Duktape development headers not found (or explicitly opt into the tested Debian 2.7 ABI)")
  else()
    set(lo6rs_duktape_reason "")
    add_library(lo6rs_duktape INTERFACE)
    target_sources(lo6rs_duktape INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/duktape.cpp")
    target_link_libraries(lo6rs_duktape INTERFACE lo6rs ${DUKTAPE_LIBRARY})
    if(EXISTS "${DUKTAPE_INCLUDE_DIR}/duktape.h")
      target_include_directories(lo6rs_duktape INTERFACE ${DUKTAPE_INCLUDE_DIR})
    else()
      target_compile_definitions(lo6rs_duktape INTERFACE LO6RS_DUKTAPE_DEBIAN_ABI=1)
    endif()
  endif()
  if(lo6rs_duktape_reason)
    lo6rs_engine_unavailable(duktape Duktape)
  endif()
endif()
if(lo6rs_testing)
  set(lo6rs_javascript_conformance_sources
    tests/duktape.cpp
    tests/javascript_conformance/callables.cpp
    tests/javascript_conformance/custom_values.cpp
    tests/javascript_conformance/fixture.cpp
    tests/javascript_conformance/properties.cpp
    tests/javascript_conformance/runtime_classes.cpp)
  if(TARGET lo6rs_duktape)
    add_executable(lo6rs_duktape_tests ${lo6rs_javascript_conformance_sources})
    target_link_libraries(lo6rs_duktape_tests PRIVATE lo6rs_duktape)
    add_test(NAME lo6rs_duktape_tests COMMAND lo6rs_duktape_tests)
  else()
    lo6rs_skipped_test(lo6rs_duktape_tests duktape)
  endif()
endif()
set(lo6rs_node_reason "Node/V8 disabled (LO6RS_WITH_NODE=OFF)")
if(NOT lo6rs_node_mode STREQUAL "OFF")
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    set(lo6rs_node_reason "Node addon build is currently supported on Linux and macOS")
  else()
    lo6rs_brew_keg(node node_prefix)
    find_program(LO6RS_NODE_EXECUTABLE node HINTS ${node_prefix} PATH_SUFFIXES bin)
    get_filename_component(lo6rs_node_real "${LO6RS_NODE_EXECUTABLE}" REALPATH)
    get_filename_component(lo6rs_node_bin "${lo6rs_node_real}" DIRECTORY)
    find_path(LO6RS_NODE_INCLUDE_DIR node_api.h
      HINTS "${lo6rs_node_bin}/../include/node" /usr/include/node)
    if(NOT EXISTS "${LO6RS_NODE_EXECUTABLE}")
      set(lo6rs_node_reason "Node executable not found")
    elseif(NOT EXISTS "${LO6RS_NODE_INCLUDE_DIR}/node_api.h")
      set(lo6rs_node_reason "Node-API development headers not found")
    else()
      execute_process(COMMAND "${LO6RS_NODE_EXECUTABLE}" -p
        "Boolean(process.versions.v8 && Number(process.versions.napi) >= 8)"
        RESULT_VARIABLE node_result OUTPUT_VARIABLE node_capability
        OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
      if(NOT node_result STREQUAL "0" OR NOT node_capability STREQUAL "true")
        set(lo6rs_node_reason "Node runtime with V8 and Node-API 8 or later not available")
      else()
        set(lo6rs_node_reason "")
        add_library(lo6rs_node INTERFACE)
        target_sources(lo6rs_node INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/node.cpp")
        target_link_libraries(lo6rs_node INTERFACE lo6rs)
        target_include_directories(lo6rs_node SYSTEM INTERFACE "${LO6RS_NODE_INCLUDE_DIR}")
        target_compile_definitions(lo6rs_node INTERFACE NAPI_VERSION=8)
        if(APPLE)
          target_link_options(lo6rs_node INTERFACE "LINKER:-undefined,dynamic_lookup")
        endif()
      endif()
    endif()
  endif()
  if(lo6rs_node_reason)
    lo6rs_engine_unavailable(node "Node/V8")
  endif()
endif()
if(lo6rs_testing)
  if(TARGET lo6rs_node)
    add_library(lo6rs_node_tests MODULE ${lo6rs_javascript_conformance_sources} tests/memory/default.cpp tests/metadata_contract/empty.cpp)
    target_link_libraries(lo6rs_node_tests PRIVATE lo6rs_node)
    target_compile_definitions(lo6rs_node_tests PRIVATE LO6RS_TEST_NODE=1)
    set_target_properties(lo6rs_node_tests PROPERTIES PREFIX "" SUFFIX ".node")
    target_compile_options(lo6rs_node_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME lo6rs_node_tests COMMAND "${LO6RS_NODE_EXECUTABLE}"
      "${CMAKE_CURRENT_SOURCE_DIR}/tests/node_runner.js" "$<TARGET_FILE:lo6rs_node_tests>")
  else()
    lo6rs_skipped_test(lo6rs_node_tests node)
  endif()
endif()
# Run the embedded component's independent suite with normal LO6RS tests.
# Keep test-only targets out of applications consuming the LO6RS core.
if(lo6rs_testing OR lo6rs_standalone)
  function(lo6rs_add_ilcpl_tests)
    set(ILCPL_BUILD_TESTS ${lo6rs_testing})
    set(ILCPL_BUILD_CONTRACT_TESTS ${lo6rs_testing})
    set(ILCPL_DEVELOPER_TARGETS ${lo6rs_standalone})
    # Reuse the same verified SDK/runtime selection as the parent; do not
    # introduce an SDK dependency into a core-only configuration.
    if(lo6rs_testing AND TARGET lo6rs_node)
      set(ILCPL_WITH_NODE ON)
      set(ILCPL_NODE_EXECUTABLE "${LO6RS_NODE_EXECUTABLE}")
      set(ILCPL_NODE_INCLUDE_DIR "${LO6RS_NODE_INCLUDE_DIR}")
    endif()
    add_subdirectory(ILCPL)
  endfunction()
  lo6rs_add_ilcpl_tests()
  if(lo6rs_standalone)
    foreach(target format format-check doxygen doxygen-markdown)
      add_dependencies(${target} ilcpl-${target})
    endforeach()
  endif()
endif()
set(lo6rs_lua_reason "Lua disabled (LO6RS_WITH_LUA=OFF)")
if(NOT lo6rs_lua_mode STREQUAL "OFF")
  function(lo6rs_find_lua)
    lo6rs_brew_keg(lua@5.4 lua_prefix)
    if(lua_prefix)
      list(PREPEND CMAKE_PREFIX_PATH "${lua_prefix}")
    endif()
    find_package(Lua 5.4 EXACT QUIET)
    foreach(var LUA_FOUND LUA_VERSION_STRING LUA_INCLUDE_DIR LUA_LIBRARIES)
      set(${var} "${${var}}" PARENT_SCOPE)
    endforeach()
  endfunction()
  lo6rs_find_lua()
  if(NOT LUA_FOUND OR NOT LUA_VERSION_STRING MATCHES "^5\\.4\\.")
    set(lo6rs_lua_reason "Lua 5.4 development SDK not found")
    lo6rs_engine_unavailable(lua Lua)
  else()
    set(lo6rs_lua_reason "")
    add_library(lo6rs_lua INTERFACE)
    target_sources(lo6rs_lua INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/lua.cpp")
    target_include_directories(lo6rs_lua SYSTEM INTERFACE ${LUA_INCLUDE_DIR})
    target_link_libraries(lo6rs_lua INTERFACE lo6rs ${LUA_LIBRARIES})
  endif()
endif()
if(lo6rs_testing)
  if(TARGET lo6rs_lua)
    lo6rs_test(lo6rs_lua_tests tests/lua.cpp)
    target_link_libraries(lo6rs_lua_tests PRIVATE lo6rs_lua)
  else()
    lo6rs_skipped_test(lo6rs_lua_tests lua)
  endif()
  add_test(NAME lo6rs_optional_engine_contract COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/optional_engines/run.cmake)
endif()
# PhysicsFS is a separate opt-in target for consumers; the core target never
# links it. Standalone AUTO probes the installed header and link library.
set(lo6rs_physfs_reason "PhysicsFS disabled (LO6RS_WITH_PHYSFS=OFF)")
if(NOT lo6rs_physfs_mode STREQUAL "OFF")
  lo6rs_brew_keg(physfs physfs_prefix)
  find_path(PHYSFS_INCLUDE_DIR physfs.h HINTS ${physfs_prefix} PATH_SUFFIXES include include/physfs)
  find_library(PHYSFS_LIBRARY NAMES physfs HINTS ${physfs_prefix} PATH_SUFFIXES lib)
  if(NOT EXISTS "${PHYSFS_INCLUDE_DIR}/physfs.h" OR NOT EXISTS "${PHYSFS_LIBRARY}")
    set(lo6rs_physfs_reason "PhysicsFS 3.x development SDK not found")
  else()
    include(CheckCXXSourceCompiles)
    function(lo6rs_check_physfs)
      set(CMAKE_CXX_STANDARD 20)
      set(CMAKE_REQUIRED_INCLUDES "${PHYSFS_INCLUDE_DIR}")
      set(CMAKE_REQUIRED_LIBRARIES "${PHYSFS_LIBRARY}")
      # Recheck on reconfiguration: an SDK may have been upgraded in place.
      unset(LO6RS_PHYSFS_LINKS CACHE)
      check_cxx_source_compiles([=[
#include <physfs.h>
#if PHYSFS_VER_MAJOR < 3
#error PhysicsFS 3 or later required
#endif
int main() {
  PHYSFS_Stat st{};
  PHYSFS_stat("", &st);
  return PHYSFS_getErrorByCode(PHYSFS_getLastErrorCode()) == nullptr;
}
]=] LO6RS_PHYSFS_LINKS)
      set(LO6RS_PHYSFS_LINKS "${LO6RS_PHYSFS_LINKS}" PARENT_SCOPE)
    endfunction()
    lo6rs_check_physfs()
    if(LO6RS_PHYSFS_LINKS)
      set(lo6rs_physfs_reason "")
      add_library(lo6rs_physfs INTERFACE)
      add_library(lo6rs::physfs ALIAS lo6rs_physfs)
      target_link_libraries(lo6rs_physfs INTERFACE lo6rs "${PHYSFS_LIBRARY}")
      target_include_directories(lo6rs_physfs SYSTEM INTERFACE "${PHYSFS_INCLUDE_DIR}")
    else()
      set(lo6rs_physfs_reason "PhysicsFS 3.x headers/library failed the compile/link probe")
    endif()
  endif()
endif()
set(lo6rs_physfs_help "${lo6rs_physfs_reason}. Install PhysicsFS 3 or later (macOS: brew install physfs; Debian/Ubuntu: apt install libphysfs-dev). Reconfigure with -DLO6RS_WITH_PHYSFS=AUTO (automatic) or -DLO6RS_WITH_PHYSFS=ON (required). For nonstandard paths set -DPHYSFS_INCLUDE_DIR and -DPHYSFS_LIBRARY or CMAKE_PREFIX_PATH.")
if(lo6rs_physfs_reason AND lo6rs_physfs_mode STREQUAL "ON")
  message(FATAL_ERROR "PhysicsFS unavailable: ${lo6rs_physfs_help}")
endif()
if(lo6rs_testing)
  lo6rs_test(lo6rs_virtual_filesystem_tests tests/virtual_filesystem.cpp)
  if(TARGET lo6rs_physfs)
    add_executable(lo6rs_physfs_tests tests/physfs.cpp)
    target_link_libraries(lo6rs_physfs_tests PRIVATE lo6rs_physfs)
    add_test(NAME lo6rs_physfs_tests COMMAND lo6rs_physfs_tests "${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/physfs")
  else()
    add_test(NAME lo6rs_physfs_tests COMMAND ${CMAKE_COMMAND} -E echo "LO6RS_SKIP: ${lo6rs_physfs_help}")
    set_tests_properties(lo6rs_physfs_tests PROPERTIES SKIP_REGULAR_EXPRESSION "LO6RS_SKIP:" LABELS "optional-physfs")
  endif()
  add_test(NAME lo6rs_optional_physfs_contract COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/optional_physfs/run.cmake)
endif()
if(lo6rs_standalone)
  set(lo6rs_physfs_status "")
  if(lo6rs_testing AND lo6rs_physfs_reason)
    set(lo6rs_physfs_status "LO6RS optional PhysicsFS tests: ${lo6rs_physfs_help}\n")
    message(STATUS "${lo6rs_physfs_status}")
  endif()
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-physfs-status.txt" "${lo6rs_physfs_status}")
endif()
# CTest's normal --output-on-failure hides skipped-test stdout. Show the
# configured status once at configure time and again after `make test`.
# This is a configuration summary, not a claim about a filtered test run.
if(lo6rs_standalone)
  set(lo6rs_scripting_status "")
  if(lo6rs_testing)
    foreach(engine duktape node lua)
      if(lo6rs_${engine}_reason)
        lo6rs_engine_diagnostic(${engine} diagnostic)
        string(APPEND lo6rs_scripting_status "  ${diagnostic}\n")
      endif()
    endforeach()
    if(lo6rs_scripting_status)
      string(PREPEND lo6rs_scripting_status "LO6RS scripting test availability (configured unavailable adapters):\n")
      string(APPEND lo6rs_scripting_status "  Reconfigure and rebuild after installation; pass any needed -D options to CMake (or make test CMAKE_ARGS=...).\n  For individual skip output: ctest --test-dir <build-dir> -V -L optional-scripting\n")
      message(STATUS "${lo6rs_scripting_status}")
    endif()
  endif()
  # Overwrite even when all engines are enabled; stale hints must disappear.
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/lo6rs-scripting-status.txt" "${lo6rs_scripting_status}")
endif()
set(lo6rs_has_duktape OFF)
if(TARGET lo6rs_duktape)
  set(lo6rs_has_duktape ON)
endif()
if(lo6rs_testing)
  add_test(NAME lo6rs_installed_consumer COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DFLAGS=${CMAKE_CXX_FLAGS}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    "-DANY_BACKEND=${lo6rs_any_backend}" "-DBOOST_DIR=${Boost_DIR}"
    "-DTOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/consumer/run.cmake)
  set_tests_properties(lo6rs_installed_consumer PROPERTIES RUN_SERIAL TRUE)
  set(contract_dir ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts)
  lo6rs_test(lo6rs_tree_sections_tests tests/tree_sections.cpp)
  lo6rs_test(lo6rs_object_traversal_tests tests/object_traversal.cpp)
  lo6rs_test(lo6rs_class_publication_tests tests/class_publication.cpp)
  lo6rs_test(lo6rs_context_contract_tests tests/context_contract.cpp)
  lo6rs_test(lo6rs_compiled_operation_tests tests/compiled_operation.cpp)
  lo6rs_test(lo6rs_reconstruction_factories_tests tests/reconstruction_factories.cpp)
  lo6rs_test(lo6rs_parameterized_tree_tests tests/parameterized_tree.cpp)
  target_include_directories(lo6rs_parameterized_tree_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_parameterized_tree_tests PRIVATE LO6RS_FORMAT_CONFIG="parameterized_tree_config.hpp")
  lo6rs_test(lo6rs_identified_tree_tests tests/identified_tree.cpp)
  target_include_directories(lo6rs_identified_tree_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_identified_tree_tests PRIVATE LO6RS_FORMAT_CONFIG="identified_tree_config.hpp")
  lo6rs_test(lo6rs_contextual_sequence_tests tests/contextual_sequence.cpp)
  target_include_directories(lo6rs_contextual_sequence_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_contextual_sequence_tests PRIVATE LO6RS_FORMAT_CONFIG="contextual_sequence_config.hpp")
  lo6rs_test(lo6rs_sectioned_graph_tests tests/sectioned_graph.cpp)
  target_sources(lo6rs_sectioned_graph_tests PRIVATE
    tests/sectioned_graph/dictionary.cpp
    tests/sectioned_graph/envelope.cpp
    tests/sectioned_graph/parameterized.cpp)
  target_include_directories(lo6rs_sectioned_graph_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_sectioned_graph_tests PRIVATE LO6RS_FORMAT_CONFIG="sectioned_graph_config.hpp")
  lo6rs_test(lo6rs_graph_preflight_tests tests/graph_preflight.cpp)
  target_include_directories(lo6rs_graph_preflight_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_graph_preflight_tests PRIVATE LO6RS_FORMAT_CONFIG="inline_preflight_config.hpp")
  # Graph and tree reconstruction share structural evidence traversal, but not
  # each other's object ownership engine. Physical record preflight is reflection-free.
  foreach(component graph/object_graph graph/identity graph/options graph/records graph/recovery graph/inline_write graph/read_session graph/read graph/write tree/capture tree/framing tree/discovery tree/read_session tree/read tree/write detail/reconstruction_context detail/recovery_scan detail/unknown_class_policy detail/object_traversal detail/object_construction tree)
    string(REPLACE "/" "-" stem "${component}")
    set(probe "${CMAKE_CURRENT_BINARY_DIR}/reconstruction-header-tests/${stem}.cpp")
    set(check "")
    set(guard "")
    if(component MATCHES "^(graph/identity|detail/reconstruction_context|detail/object_traversal)$")
      set(guard "#undef LO6RS_FORMAT_CONFIG\n#define LO6RS_FORMAT_CONFIG \"lo6rs-unavailable-format-config.hpp\"\n")
    endif()
    if(component MATCHES "^(graph/identity|graph/options|graph/records|detail/reconstruction_context|detail/object_traversal)$")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::CObject>);\n")
    elseif(component STREQUAL "tree" OR component MATCHES "^tree/(read|write)$")
      set(check "template<class T> concept Complete = requires { sizeof(T); };\nstatic_assert(!Complete<lo6rs::serialization::CObjectGraph>);\n")
    endif()
    file(GENERATE OUTPUT "${probe}" CONTENT "${guard}#include <lo6rs/${component}.hpp>\n#include <lo6rs/${component}.hpp>\n${check}")
    target_sources(lo6rs_graph_preflight_tests PRIVATE "${probe}")
  endforeach()
  lo6rs_test(lo6rs_merge_text_tests tests/merge_text.cpp)
  target_sources(lo6rs_merge_text_tests PRIVATE
    tests/merge_text/embedded_population.cpp
    tests/merge_text/fixture.cpp
    tests/merge_text/opaque_layout.cpp
    tests/merge_text/population.cpp
    tests/merge_text/rejection.cpp
    tests/merge_text/roundtrip.cpp
    tests/merge_text/unknown_classes.cpp)
  target_include_directories(lo6rs_merge_text_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_merge_text_tests PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  lo6rs_test(lo6rs_merge_graph_tests tests/merge_graph.cpp)
  target_include_directories(lo6rs_merge_graph_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_merge_graph_tests PRIVATE LO6RS_FORMAT_CONFIG="merge_text_config.hpp")
  lo6rs_test(lo6rs_unknown_framed_tests tests/unknown_framed.cpp)
  target_include_directories(lo6rs_unknown_framed_tests PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_unknown_framed_tests PRIVATE LO6RS_FORMAT_CONFIG="framed_config.hpp")
  foreach(area editor_formats editor_binary_only)
    lo6rs_test(lo6rs_${area}_tests tests/build_contracts/editor_formats.cpp)
    target_include_directories(lo6rs_${area}_tests PRIVATE ${contract_dir})
    target_compile_definitions(lo6rs_${area}_tests PRIVATE LO6RS_FORMAT_CONFIG="editor_formats_config.hpp")
  endforeach()
  target_compile_definitions(lo6rs_editor_binary_only_tests PRIVATE LO6RS_EDITOR_BINARY_ONLY=1)

  add_test(NAME lo6rs_failure_diagnostics COMMAND ${CMAKE_COMMAND} -P ${contract_dir}/failure_diagnostics_test.cmake)
  if(Python3_Interpreter_FOUND)
    add_test(NAME lo6rs_msvc_runtime_diagnostics_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/ci/test_msvc_runtime_diagnostics.py")
  endif()
  add_library(lo6rs_contract_archive STATIC ${contract_dir}/archive.cpp)
  target_link_libraries(lo6rs_contract_archive PRIVATE lo6rs)
  target_include_directories(lo6rs_contract_archive PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_contract_archive PRIVATE LO6RS_FORMAT_CONFIG="config.hpp" LO6RS_EXTRA_CODEC=1)
  add_executable(lo6rs_build_contracts ${contract_dir}/child.cpp ${contract_dir}/parent.cpp ${contract_dir}/positive.cpp ${contract_dir}/custom.cpp)
  target_link_libraries(lo6rs_build_contracts PRIVATE lo6rs lo6rs_contract_archive)
  target_include_directories(lo6rs_build_contracts PRIVATE ${contract_dir})
  target_compile_definitions(lo6rs_build_contracts PRIVATE LO6RS_FORMAT_CONFIG="config.hpp" LO6RS_EXTRA_CODEC=1)
  add_test(NAME lo6rs_build_contracts COMMAND lo6rs_build_contracts)
  lo6rs_test(lo6rs_strict_no_placeholder ${contract_dir}/strict_no_placeholder.cpp)
  add_executable(lo6rs_split_unknown ${contract_dir}/unknown_holder.cpp ${contract_dir}/unknown_base.cpp ${contract_dir}/unknown_positive.cpp)
  target_link_libraries(lo6rs_split_unknown PRIVATE lo6rs)
  add_test(NAME lo6rs_split_unknown COMMAND lo6rs_split_unknown)
  function(lo6rs_negative_target kind name regex)
    if(kind STREQUAL "compile")
      # Compile-only contracts must fail before linking. Do not compile or
      # link an unrelated default allocator for every rejected source.
      add_library(${name} OBJECT EXCLUDE_FROM_ALL ${ARGN})
    else()
      add_executable(${name} EXCLUDE_FROM_ALL ${ARGN})
    endif()
    target_link_libraries(${name} PRIVATE lo6rs)
    target_include_directories(${name} PRIVATE ${contract_dir})
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND} -DBUILD_DIR=${CMAKE_BINARY_DIR} -DTARGET=${name} -DCONFIG=$<CONFIG> "-DEXPECTED=${regex}" -P ${contract_dir}/expect_failure.cmake)
    set_tests_properties(${name} PROPERTIES RUN_SERIAL TRUE)
  endfunction()
  function(lo6rs_negative name regex)
    lo6rs_negative_target(link ${name} "${regex}" ${ARGN})
  endfunction()
  function(lo6rs_negative_compile name regex)
    lo6rs_negative_target(compile ${name} "${regex}" ${ARGN})
  endfunction()
  lo6rs_negative_compile(reject_missing_generated_factory "automatic native bridge requires a compatible unknown factory" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_missing_generated_factory PRIVATE REJECT_MISSING_GENERATED_FACTORY=1)
  lo6rs_negative_compile(reject_nonrecoverable_target "nonrecoverable native class cannot be a permissive target" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_nonrecoverable_target PRIVATE REJECT_NONRECOVERABLE_TARGET=1)
  lo6rs_negative(reject_missing_custom_factory "lo6rsMakeCustomUnknown" ${contract_dir}/bridge_factory_negative.cpp)
  target_compile_definitions(reject_missing_custom_factory PRIVATE REJECT_MISSING_CUSTOM_FACTORY=1)
  lo6rs_negative_compile(reject_final_inheritable_method "final class cannot expose generated overrides" ${contract_dir}/final_inheritable_method.cpp)
  lo6rs_negative_compile(reject_generated_final_method "final" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_final_method PRIVATE REJECT_FINAL_METHOD=1)
  lo6rs_negative_compile(reject_generated_reference_method "generated methods require" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_reference_method PRIVATE REJECT_REFERENCE_METHOD=1)
  lo6rs_negative_compile(reject_generated_incomplete_abstract "generated bridge missing a native abstract method" ${contract_dir}/generated_method_negative.cpp)
  include(${contract_dir}/policy_diagnostics.cmake)
  lo6rs_negative_compile(reject_generated_boolean_policy "${lo6rs_boolean_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_boolean_policy PRIVATE REJECT_BOOLEAN_POLICY=1)
  lo6rs_negative_compile(reject_generated_invalid_policy "${lo6rs_invalid_policy_diagnostic}" ${contract_dir}/generated_method_negative.cpp)
  target_compile_definitions(reject_generated_invalid_policy PRIVATE REJECT_INVALID_POLICY=1)
  lo6rs_negative_compile(reject_wrong_property "add_property|deduced conflicting|no matching" ${contract_dir}/wrong_property.cpp)
  lo6rs_negative_compile(reject_native_pointer "serializable property must implement both directions" ${contract_dir}/native_pointer_property.cpp)
  lo6rs_negative_compile(reject_missing_read "serializable property must implement both directions" ${contract_dir}/missing_read.cpp)
  lo6rs_negative_compile(reject_missing_write "serializable property must implement both directions" ${contract_dir}/missing_write.cpp)
  lo6rs_negative_compile(reject_missing_format "serializable property must implement both directions" ${contract_dir}/missing_format.cpp)
  target_compile_definitions(reject_missing_format PRIVATE LO6RS_FORMAT_CONFIG="config.hpp")
  lo6rs_negative_compile(reject_missing_catalog_dependency "missing resource list prerequisite" ${contract_dir}/missing_catalog_dependency.cpp)
  lo6rs_negative_compile(reject_cyclic_catalog_dependency "cyclic resource list dependency" ${contract_dir}/cyclic_catalog_dependency.cpp)
  lo6rs_negative_compile(reject_undeclared_resource_reference "undeclared resource list dependency" ${contract_dir}/undeclared_resource_reference.cpp)
  lo6rs_negative_compile(reject_bypass_resource_setter "deleted|inaccessible|C2280" ${contract_dir}/bypass_resource_setter.cpp)
  lo6rs_negative_compile(reject_missing_resource_callback "onMissingCallback" ${contract_dir}/missing_resource_callback.cpp)
  lo6rs_negative_compile(reject_static_enum_duplicate_programmatic "duplicate static enum label|C2131|C7595" ${contract_dir}/duplicate_static_enum.cpp)
  foreach(kind DUPLICATE_VALUE DUPLICATE_HUMAN EMPTY_NAME)
    string(TOLOWER "${kind}" suffix)
    lo6rs_negative_compile(reject_static_enum_${suffix} "duplicate static enum label|empty static enum|C2131|C7595" ${contract_dir}/duplicate_static_enum.cpp)
    target_compile_definitions(reject_static_enum_${suffix} PRIVATE LO6RS_STATIC_ENUM_${kind}=1)
  endforeach()
  lo6rs_negative_compile(reject_static_enum_empty_list "empty static enum labels" ${contract_dir}/duplicate_static_enum.cpp)
  target_compile_definitions(reject_static_enum_empty_list PRIVATE LO6RS_STATIC_ENUM_EMPTY_LIST=1)
  lo6rs_negative(reject_missing_link "undefined reference|unresolved external|Undefined symbols" ${contract_dir}/missing_link.cpp ${contract_dir}/custom.cpp)
  target_compile_definitions(reject_missing_link PRIVATE LO6RS_MISSING_WIRE_DEFINITION=1)
endif()
option(LO6RS_WITH_NCURSES "Build optional ncurses editor" OFF)
option(LO6RS_NCURSES_DEBIAN_ABI "Use the tested ncursesw 6 Debian ABI without headers" OFF)
if(LO6RS_WITH_NCURSES)
  find_package(Curses QUIET)
  add_library(lo6rs_ncurses INTERFACE)
  target_sources(lo6rs_ncurses INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/ncurses.cpp")
  target_link_libraries(lo6rs_ncurses INTERFACE lo6rs)
  if(CURSES_FOUND)
    target_include_directories(lo6rs_ncurses INTERFACE ${CURSES_INCLUDE_DIRS})
    target_link_libraries(lo6rs_ncurses INTERFACE ${CURSES_LIBRARIES})
  elseif(LO6RS_NCURSES_DEBIAN_ABI AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_library(NCURSES_RUNTIME NAMES libncursesw.so.6 REQUIRED)
    target_link_libraries(lo6rs_ncurses INTERFACE ${NCURSES_RUNTIME})
    target_compile_definitions(lo6rs_ncurses INTERFACE LO6RS_NCURSES_DEBIAN_ABI=1)
  else()
    message(FATAL_ERROR "ncurses development headers required")
  endif()
  if(lo6rs_testing AND UNIX)
    # An explicitly enabled adapter must not silently lose its integration test.
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_executable(lo6rs_ncurses_test tests/ncurses.cpp)
    target_link_libraries(lo6rs_ncurses_test PRIVATE lo6rs_ncurses)
    add_test(NAME lo6rs_ncurses_pty COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/terminal_pty.py $<TARGET_FILE:lo6rs_ncurses_test>)
    set_tests_properties(lo6rs_ncurses_pty PROPERTIES TIMEOUT 12)
    add_executable(lo6rs_ncurses_collections_test tests/ncurses_collections.cpp)
    target_link_libraries(lo6rs_ncurses_collections_test PRIVATE lo6rs_ncurses)
    add_test(NAME lo6rs_ncurses_collections_pty COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tests/terminal_pty.py $<TARGET_FILE:lo6rs_ncurses_collections_test> collections)
    set_tests_properties(lo6rs_ncurses_collections_pty PROPERTIES TIMEOUT 12)
  endif()
endif()
# Optional SDK-based targets. Tests run when the corresponding SDK is installed.
option(LO6RS_WITH_QT "Build the Qt Widgets editor backend" OFF)
if(LO6RS_WITH_QT)
  find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Widgets)
  find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Widgets)
  add_library(lo6rs_qt INTERFACE)
  target_sources(lo6rs_qt INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/qt.cpp")
  target_link_libraries(lo6rs_qt INTERFACE lo6rs Qt${QT_VERSION_MAJOR}::Widgets)
  if(lo6rs_testing)
    add_executable(lo6rs_qt_test tests/qt.cpp)
    target_link_libraries(lo6rs_qt_test PRIVATE lo6rs_qt Qt${QT_VERSION_MAJOR}::Widgets)
    add_test(NAME lo6rs_qt_test COMMAND lo6rs_qt_test)
    set_tests_properties(lo6rs_qt_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 5)
  endif()
endif()
option(LO6RS_WITH_IMGUI "Build the Dear ImGui editor backend" OFF)
if(LO6RS_WITH_IMGUI)
  if(NOT TARGET imgui::imgui)
    find_package(imgui CONFIG QUIET)
  endif()
  if(TARGET imgui::imgui)
    set(lo6rs_imgui_dependency imgui::imgui)
  elseif(TARGET imgui)
    set(lo6rs_imgui_dependency imgui)
  else()
    find_package(PkgConfig QUIET)
    if(PkgConfig_FOUND)
      pkg_check_modules(IMGUI_PKG QUIET IMPORTED_TARGET imgui)
    endif()
    if(TARGET PkgConfig::IMGUI_PKG)
      set(lo6rs_imgui_dependency PkgConfig::IMGUI_PKG)
    else()
    find_path(IMGUI_INCLUDE_DIR imgui.h PATH_SUFFIXES imgui REQUIRED)
    find_library(IMGUI_LIBRARY imgui REQUIRED)
    add_library(lo6rs_external_imgui INTERFACE)
    target_include_directories(lo6rs_external_imgui INTERFACE ${IMGUI_INCLUDE_DIR})
    target_link_libraries(lo6rs_external_imgui INTERFACE ${IMGUI_LIBRARY})
    set(lo6rs_imgui_dependency lo6rs_external_imgui)
    endif()
  endif()
  add_library(lo6rs_imgui INTERFACE)
  target_sources(lo6rs_imgui INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/src/imgui.cpp")
  target_link_libraries(lo6rs_imgui INTERFACE lo6rs ${lo6rs_imgui_dependency})
  if(lo6rs_testing)
    add_executable(lo6rs_imgui_test tests/imgui.cpp)
    target_link_libraries(lo6rs_imgui_test PRIVATE lo6rs_imgui ${lo6rs_imgui_dependency})
    add_test(NAME lo6rs_imgui_test COMMAND lo6rs_imgui_test)
  endif()
endif()
option(LO6RS_BUILD_EXAMPLES "Build demonstration applications" ${lo6rs_standalone})
if(LO6RS_BUILD_EXAMPLES)
  # The same native application and persistent schema are used by all engine hosts.
  set(lo6rs_alife_model_sources
    examples/alife/model/prototypes.cpp
    examples/alife/model/creature.cpp
    examples/alife/model/world.cpp
    examples/alife/model/reflection.cpp
    examples/alife/asset_format.cpp
    examples/alife/level.cpp
    examples/alife/allocation_profile.cpp
    examples/alife/metadata_provider.cpp)
  set(lo6rs_alife_simulation_sources
    examples/alife/simulation/random.cpp
    examples/alife/simulation/creatures.cpp
    examples/alife/simulation/validate.cpp
    examples/alife/simulation/steering.cpp
    examples/alife/simulation/fields.cpp
    examples/alife/simulation/clonal_birth.cpp
    examples/alife/simulation/founder_brood.cpp
    examples/alife/simulation/reproduction.cpp
    examples/alife/simulation/cleanup.cpp
    examples/alife/simulation/generation.cpp)
  set(lo6rs_alife_sources
    examples/alife/main.cpp
    ${lo6rs_alife_model_sources}
    ${lo6rs_alife_simulation_sources}
    examples/alife/scenarios/level_generation.cpp
    examples/alife/runtime/behavior.cpp
    examples/alife/runtime/document_context.cpp
    examples/alife/runtime/recovery.cpp
    examples/alife/runtime/species.cpp
    examples/alife/scenarios/colonies.cpp
    examples/alife/scenarios/ecology.cpp
    examples/alife/scenarios/experiment.cpp
    examples/alife/scenarios/new_game.cpp
    examples/alife/scenarios/reproductive.cpp
    examples/alife/tests/cooperative.cpp
    examples/alife/tests/ecology.cpp
    examples/alife/tests/evolving_trails.cpp
    examples/alife/tests/experiment.cpp
    examples/alife/tests/genome.cpp
    examples/alife/tests/learned_trails.cpp
    examples/alife/tests/local_contracts.cpp
    examples/alife/tests/mechanics.cpp
    examples/alife/tests/native_copy.cpp
    examples/alife/tests/property_contracts.cpp
    examples/alife/tests/prototypes.cpp
    examples/alife/tests/replay.cpp
    examples/alife/tests/reproduction.cpp
    examples/alife/tests/runtime_behavior.cpp
    examples/alife/tests/script_species.cpp
    examples/alife/tests/target_graph.cpp
    examples/alife/tests/trails.cpp
    examples/alife/persistence.cpp
    examples/alife/display.cpp
    examples/alife/localization.cpp
    examples/alife/inspector.cpp
    examples/alife/play.cpp)
  add_executable(lo6rs_alife ${lo6rs_alife_sources})
  if(lo6rs_testing)
    # Link only the persistent model and its provider/asset format, not main,
    # simulation or any UI/engine implementation.
    add_executable(lo6rs_alife_model_contract examples/alife/tests/model_contract.cpp
      ${lo6rs_alife_model_sources})
    target_include_directories(lo6rs_alife_model_contract PRIVATE examples/alife)
    target_compile_definitions(lo6rs_alife_model_contract PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_model_contract PRIVATE lo6rs)
    add_test(NAME lo6rs_alife_model_contract COMMAND lo6rs_alife_model_contract)
    # The native kernel has no dependency on file I/O, runtime hosts or CLI.
    add_executable(lo6rs_alife_simulation_contract examples/alife/tests/simulation_contract.cpp
      ${lo6rs_alife_model_sources} ${lo6rs_alife_simulation_sources})
    target_include_directories(lo6rs_alife_simulation_contract PRIVATE examples/alife)
    target_compile_definitions(lo6rs_alife_simulation_contract PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_simulation_contract PRIVATE lo6rs)
    add_test(NAME lo6rs_alife_simulation_contract COMMAND lo6rs_alife_simulation_contract)
  endif()
  target_include_directories(lo6rs_alife PRIVATE examples/alife)
  target_compile_definitions(lo6rs_alife PRIVATE LO6RS_FORMAT_CONFIG="format_config.hpp")
  if(TARGET lo6rs_duktape)
    target_sources(lo6rs_alife PRIVATE examples/alife/javascript_behavior.cpp)
    target_link_libraries(lo6rs_alife PRIVATE lo6rs_duktape)
    target_compile_definitions(lo6rs_alife PRIVATE LO6RS_ALIFE_JS=1)
  endif()
  find_package(Threads REQUIRED)
  target_link_libraries(lo6rs_alife PRIVATE lo6rs Threads::Threads)
  if(MSVC)
    target_compile_options(lo6rs_alife PRIVATE /W4)
    # ALife's dense native graph fixtures use a larger application depth budget
    # than the library default. Match a typical Unix main-thread stack reserve
    # without changing the graph limits or the LO6RS consumer link interface.
    target_link_options(lo6rs_alife PRIVATE /STACK:8388608)
  else()
    target_compile_options(lo6rs_alife PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  if(TARGET lo6rs_node)
    add_library(lo6rs_alife_node MODULE ${lo6rs_alife_sources}
      examples/alife/javascript_behavior.cpp examples/alife/node_main.cpp)
    target_include_directories(lo6rs_alife_node PRIVATE examples/alife)
    target_compile_definitions(lo6rs_alife_node PRIVATE LO6RS_ALIFE_JS=1 LO6RS_ALIFE_NODE=1 LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_node PRIVATE lo6rs_node Threads::Threads)
    target_compile_options(lo6rs_alife_node PRIVATE -Wall -Wextra -Wpedantic)
    set_target_properties(lo6rs_alife_node PROPERTIES PREFIX "" SUFFIX ".node")
    if(lo6rs_testing)
      set(node_cli "${LO6RS_NODE_EXECUTABLE};${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/node_cli.js;$<TARGET_FILE:lo6rs_alife_node>")
      add_test(NAME lo6rs_alife_node_species_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=${node_cli}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-node-species"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/species_acceptance.cmake")
      add_test(NAME lo6rs_alife_node_runtime_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=${node_cli}" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-node-runtime"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
      if(TARGET lo6rs_duktape)
        add_test(NAME lo6rs_alife_cross_engine_acceptance COMMAND ${CMAKE_COMMAND}
          "-DDUKTAPE_TOOL=$<TARGET_FILE:lo6rs_alife>" "-DNODE_TOOL=${node_cli}"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-cross-engine"
          "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/cross_engine_acceptance.cmake")
      endif()
    endif()
  endif()
  if(TARGET lo6rs_lua)
    add_executable(lo6rs_alife_lua ${lo6rs_alife_sources} examples/alife/javascript_behavior.cpp)
    target_include_directories(lo6rs_alife_lua PRIVATE examples/alife)
    target_compile_definitions(lo6rs_alife_lua PRIVATE LO6RS_ALIFE_JS=1 LO6RS_ALIFE_LUA=1 LO6RS_FORMAT_CONFIG="format_config.hpp")
    target_link_libraries(lo6rs_alife_lua PRIVATE lo6rs_lua Threads::Threads)
    if(MSVC)
      target_compile_options(lo6rs_alife_lua PRIVATE /W4)
    else()
      target_compile_options(lo6rs_alife_lua PRIVATE -Wall -Wextra -Wpedantic)
    endif()
    if(lo6rs_testing)
      add_test(NAME lo6rs_alife_lua_species_acceptance COMMAND ${CMAKE_COMMAND}
        "-DLUA_TOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-lua-species"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/lua_acceptance.cmake")
      add_test(NAME lo6rs_alife_lua_runtime_acceptance COMMAND ${CMAKE_COMMAND}
        "-DTOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-lua-runtime"
        "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" -DWITH_JS=ON
        -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
      if(TARGET lo6rs_duktape AND TARGET lo6rs_node)
        add_test(NAME lo6rs_alife_cross_language_acceptance COMMAND ${CMAKE_COMMAND}
          "-DLUA_TOOL=$<TARGET_FILE:lo6rs_alife_lua>" "-DDUKTAPE_TOOL=$<TARGET_FILE:lo6rs_alife>" "-DNODE_TOOL=${node_cli}"
          "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-cross-language"
          "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
          -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/lua_acceptance.cmake")
      endif()
    endif()
  endif()
  add_custom_target(alife DEPENDS lo6rs_alife)
  if(lo6rs_testing)
    add_test(NAME lo6rs_alife_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/acceptance.cmake")
    add_test(NAME lo6rs_alife_tree_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-tree-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples"
      "-DLEGACY=${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures/alife-legacy"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/tree_acceptance.cmake")
    add_test(NAME lo6rs_alife_dynamic_acceptance COMMAND lo6rs_alife dynamic-self-test)
    add_test(NAME lo6rs_alife_experiment_acceptance COMMAND lo6rs_alife experiment-self-test)
    add_test(NAME lo6rs_alife_trail_acceptance COMMAND lo6rs_alife trail-self-test)
    add_test(NAME lo6rs_alife_reproduction_acceptance COMMAND lo6rs_alife reproduction-self-test)
    add_test(NAME lo6rs_alife_evolving_trail_acceptance COMMAND lo6rs_alife evolving-trail-self-test)
    add_test(NAME lo6rs_alife_learned_trail_acceptance COMMAND lo6rs_alife learned-trail-self-test)
    add_test(NAME lo6rs_alife_ecology_acceptance COMMAND lo6rs_alife ecology-self-test)
    add_test(NAME lo6rs_alife_genome_acceptance COMMAND lo6rs_alife genome-self-test)
    add_test(NAME lo6rs_alife_cooperative_acceptance COMMAND lo6rs_alife cooperative-self-test)
    set(species_test lo6rs_alife_species_acceptance)
    if(NOT TARGET lo6rs_duktape)
      lo6rs_skipped_test(lo6rs_alife_species_acceptance duktape)
      # The engine-free rejection contract is real coverage, not a skip.
      set(species_test lo6rs_alife_species_no_engine_acceptance)
    endif()
    add_test(NAME ${species_test} COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-species-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" "-DWITH_JS=${lo6rs_has_duktape}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/species_acceptance.cmake")
    if(NOT TARGET lo6rs_node)
      lo6rs_skipped_test(lo6rs_alife_node_species_acceptance node)
      lo6rs_skipped_test(lo6rs_alife_node_runtime_acceptance node)
    endif()
    if(NOT TARGET lo6rs_lua)
      lo6rs_skipped_test(lo6rs_alife_lua_species_acceptance lua)
      lo6rs_skipped_test(lo6rs_alife_lua_runtime_acceptance lua)
    endif()
    if(NOT (TARGET lo6rs_duktape AND TARGET lo6rs_node))
      lo6rs_skipped_test(lo6rs_alife_cross_engine_acceptance duktape node)
    endif()
    if(NOT (TARGET lo6rs_duktape AND TARGET lo6rs_node AND TARGET lo6rs_lua))
      lo6rs_skipped_test(lo6rs_alife_cross_language_acceptance duktape node lua)
    endif()
    add_test(NAME lo6rs_alife_runtime_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_alife>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/alife-runtime-acceptance"
      "-DSAMPLES=${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/samples" "-DWITH_JS=${lo6rs_has_duktape}"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/examples/alife/runtime_acceptance.cmake")
  endif()
  add_executable(lo6rs_scene_tool examples/scene.cpp)
  target_link_libraries(lo6rs_scene_tool PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_scene_acceptance COMMAND ${CMAKE_COMMAND}
      "-DTOOL=$<TARGET_FILE:lo6rs_scene_tool>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}/scene-acceptance"
      -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/scene/acceptance.cmake")
  endif()
  add_executable(lo6rs_catalog_demo examples/catalog.cpp)
  target_link_libraries(lo6rs_catalog_demo PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_catalog_demo_roundtrip COMMAND lo6rs_catalog_demo)
  endif()
  add_executable(lo6rs_graph_demo examples/graph.cpp)
  target_link_libraries(lo6rs_graph_demo PRIVATE lo6rs)
  if(lo6rs_testing)
    add_test(NAME lo6rs_graph_demo_roundtrip COMMAND lo6rs_graph_demo)
  endif()
  add_executable(lo6rs_demo examples/demo.cpp)
  target_link_libraries(lo6rs_demo PRIVATE lo6rs)
  if(TARGET lo6rs_duktape)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_duktape)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_DUKTAPE=1)
  endif()
  if(TARGET lo6rs_ncurses)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_ncurses)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_NCURSES=1)
  endif()
  if(TARGET lo6rs_qt)
    target_link_libraries(lo6rs_demo PRIVATE lo6rs_qt Qt${QT_VERSION_MAJOR}::Widgets)
    target_compile_definitions(lo6rs_demo PRIVATE LO6RS_DEMO_QT=1)
  endif()
  if(lo6rs_testing)
    add_test(NAME lo6rs_demo_roundtrip COMMAND lo6rs_demo)
    add_test(NAME lo6rs_demo_legacy COMMAND lo6rs_demo --legacy)
    set_tests_properties(lo6rs_demo_legacy PROPERTIES PASS_REGULAR_EXPRESSION "Hit Points")
    if(TARGET lo6rs_duktape)
      add_test(NAME lo6rs_demo_javascript COMMAND lo6rs_demo --script)
    else()
      lo6rs_skipped_test(lo6rs_demo_javascript duktape)
    endif()
  endif()
endif()

option(LO6RS_BUILD_BENCHMARKS "Build resource-management benchmarks" OFF)
if(LO6RS_BUILD_BENCHMARKS)
  foreach(benchmark catalog_purge catalog_cycles)
    add_executable(lo6rs_${benchmark}_benchmark benchmarks/${benchmark}.cpp)
    target_link_libraries(lo6rs_${benchmark}_benchmark PRIVATE lo6rs::core)
    if(lo6rs_testing)
      # Check the executable and its result invariants, not its elapsed time.
      add_test(NAME lo6rs_${benchmark}_smoke COMMAND lo6rs_${benchmark}_benchmark 128 4 2)
    endif()
  endforeach()
endif()

# Independent source consumer: no LO6RS archive, host-specific configuration and allocation.
if(lo6rs_testing)
  add_test(NAME lo6rs_source_consumer COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DFLAGS=${CMAKE_CXX_FLAGS}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    "-DWITH_DUKTAPE=${lo6rs_has_duktape}" "-DDUKTAPE_ABI=${LO6RS_DUKTAPE_DEBIAN_ABI}"
    "-DWITH_NCURSES=${LO6RS_WITH_NCURSES}" "-DNCURSES_ABI=${LO6RS_NCURSES_DEBIAN_ABI}"
    "-DANY_BACKEND=${lo6rs_any_backend}" "-DBOOST_DIR=${Boost_DIR}"
    "-DTOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/source_consumer/run.cmake)
  set_tests_properties(lo6rs_source_consumer PROPERTIES RUN_SERIAL TRUE)
endif()

if(lo6rs_testing)
  find_program(LO6RS_GNU_MAKE NAMES gmake make)
  if(LO6RS_GNU_MAKE)
    execute_process(COMMAND "${LO6RS_GNU_MAKE}" --version OUTPUT_VARIABLE make_version ERROR_QUIET)
    if(make_version MATCHES "GNU Make")
      add_test(NAME lo6rs_make_launcher COMMAND ${CMAKE_COMMAND}
        "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DGNU_MAKE=${LO6RS_GNU_MAKE}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/make_launcher/run.cmake)
    endif()
  endif()
endif()

# Only LO6RS-owned executables get the convenience provider. Consumers linking
# the interface target must define their own exactly once; no exported flags.
get_property(lo6rs_local_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
add_library(lo6rs_empty_metadata_provider OBJECT EXCLUDE_FROM_ALL tests/metadata_contract/empty.cpp)
target_link_libraries(lo6rs_empty_metadata_provider PRIVATE lo6rs)
foreach(target IN LISTS lo6rs_local_targets)
  get_target_property(kind ${target} TYPE)
  if(kind STREQUAL "EXECUTABLE")
    if(NOT target STREQUAL "lo6rs_alife" AND NOT target STREQUAL "lo6rs_alife_lua"
        AND NOT target STREQUAL "lo6rs_alife_model_contract"
        AND NOT target STREQUAL "lo6rs_alife_simulation_contract")
      target_sources(${target} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/tests/memory/default.cpp"
        $<TARGET_OBJECTS:lo6rs_empty_metadata_provider>)
    endif()
  endif()
endforeach()
if(lo6rs_testing)
  lo6rs_test(lo6rs_memory_any_tests tests/memory/any.cpp)
  # Pure value descriptors intentionally do not need a metadata provider.
  lo6rs_test(lo6rs_reflection_value_only_tests tests/reflection_value_only.cpp)
  target_sources(lo6rs_reflection_value_only_tests PRIVATE tests/memory/default.cpp)
  lo6rs_test(lo6rs_resource_list_narrow_tests tests/resource_list_narrow.cpp)
  target_sources(lo6rs_resource_list_narrow_tests PRIVATE tests/memory/default.cpp)
  # Standalone documentation programs supply their own providers.
  include(tests/documentation/examples.cmake)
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
  add_library(lo6rs_memory_default_provider OBJECT tests/memory/default.cpp)
  target_link_libraries(lo6rs_memory_default_provider PRIVATE lo6rs)
  add_executable(lo6rs_memory_default $<TARGET_OBJECTS:lo6rs_memory_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider>)
  target_link_libraries(lo6rs_memory_default PRIVATE lo6rs)
  add_test(NAME memory.default_provider COMMAND lo6rs_memory_default)
  add_executable(lo6rs_memory_custom $<TARGET_OBJECTS:lo6rs_memory_caller> tests/memory/provider.cpp)
  target_link_libraries(lo6rs_memory_custom PRIVATE lo6rs)
  add_test(NAME memory.same_caller_custom_provider COMMAND lo6rs_memory_custom)
  lo6rs_negative(reject_missing_allocator "undefined reference|unresolved external|Undefined symbols|LNK2019" $<TARGET_OBJECTS:lo6rs_memory_caller>)
  lo6rs_negative(reject_duplicate_allocator "multiple definition|duplicate symbol|already defined|LNK2005" $<TARGET_OBJECTS:lo6rs_memory_caller> $<TARGET_OBJECTS:lo6rs_memory_default_provider> tests/memory/duplicate.cpp)
endif()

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

if(lo6rs_testing)
  add_executable(lo6rs_runtime_layouts_tests tests/runtime_layouts.cpp tests/metadata_contract/provider.cpp tests/memory/provider.cpp)
  target_link_libraries(lo6rs_runtime_layouts_tests PRIVATE lo6rs)
  if(MSVC)
    target_compile_options(lo6rs_runtime_layouts_tests PRIVATE /W4)
  else()
    target_compile_options(lo6rs_runtime_layouts_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
  add_test(NAME lo6rs_runtime_layouts_tests COMMAND ${CMAKE_COMMAND}
    "-DPROGRAM=$<TARGET_FILE:lo6rs_runtime_layouts_tests>"
    "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/runtime-layout-fixtures"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/runtime_classes.cmake)
endif()

if(lo6rs_testing)
  add_executable(lo6rs_script_class_declarations_tests tests/script_class_declarations.cpp tests/metadata_contract/provider.cpp tests/memory/default.cpp)
  target_link_libraries(lo6rs_script_class_declarations_tests PRIVATE lo6rs)
  if(MSVC)
    target_compile_options(lo6rs_script_class_declarations_tests PRIVATE /W4)
  else()
    target_compile_options(lo6rs_script_class_declarations_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()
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
