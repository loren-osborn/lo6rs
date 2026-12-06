# Optional Node addon target and behavioral tests.
# A missing Node SDK is an error only when ILCPL_WITH_NODE was explicitly enabled.

# Optional initial Node-API reference binding. The core has no SDK dependency.
option(ILCPL_WITH_NODE "Build and test the optional Node-API binding" OFF)
if(ILCPL_WITH_NODE)
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    message(FATAL_ERROR "The initial ILCPL Node addon build supports Linux and macOS only")
  endif()
  # Match the development headers to the selected host, then ask the host
  # whether it actually provides V8 and the minimum Node-API level.
  find_program(ILCPL_NODE_EXECUTABLE NAMES node REQUIRED)
  get_filename_component(ilcpl_node_real "${ILCPL_NODE_EXECUTABLE}" REALPATH)
  get_filename_component(ilcpl_node_bin "${ilcpl_node_real}" DIRECTORY)
  find_path(ILCPL_NODE_INCLUDE_DIR node_api.h HINTS "${ilcpl_node_bin}/../include/node" /usr/include/node REQUIRED)
  execute_process(COMMAND "${ILCPL_NODE_EXECUTABLE}" -p "Boolean(process.versions.v8 && Number(process.versions.napi) >= 8)"
    RESULT_VARIABLE ilcpl_node_status OUTPUT_VARIABLE ilcpl_node_capability OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
  if(NOT ilcpl_node_status STREQUAL "0" OR NOT ilcpl_node_capability STREQUAL "true")
    message(FATAL_ERROR "ILCPL requires Node/V8 with Node-API 8 or later")
  endif()
  # This optional target adds only the headers/definitions for the binding.
  # It is deliberately not part of the installed SDK-independent package.
  add_library(ilcpl_node INTERFACE)
  add_library(ilcpl::node ALIAS ilcpl_node)
  target_link_libraries(ilcpl_node INTERFACE ilcpl::core)
  target_include_directories(ilcpl_node SYSTEM INTERFACE "${ILCPL_NODE_INCLUDE_DIR}")
  target_compile_definitions(ilcpl_node INTERFACE NAPI_VERSION=8)
  if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
    # MODULE builds the shared addon that Node loads, not a standalone app.
    # TARGET_FILE resolves the correct suffix and configuration at test time.
    function(ilcpl_add_node_test target)
      add_library(${target} MODULE tests/bindings/node_module.cpp)
      target_link_libraries(${target} PRIVATE ilcpl::node)
      set_target_properties(${target} PROPERTIES PREFIX "" SUFFIX ".node")
      # Node supplies unresolved Node-API symbols at load time on macOS.
      if(APPLE)
        target_link_options(${target} PRIVATE "-undefined" "dynamic_lookup")
      endif()
      add_test(NAME ilcpl.${target} COMMAND "${ILCPL_NODE_EXECUTABLE}" --expose-gc
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/bindings/node_contract.js" "$<TARGET_FILE:${target}>")
    endfunction()
    ilcpl_add_node_test(node_contract)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      ilcpl_add_node_test(node_contract_no_runtime)
      target_compile_options(node_contract_no_runtime PRIVATE -fno-rtti -fno-exceptions)
      target_compile_definitions(node_contract_no_runtime PRIVATE ILCPL_TEST_NO_RUNTIME=1)
    endif()
  endif()
endif()
