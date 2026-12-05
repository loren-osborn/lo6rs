cmake_minimum_required(VERSION 3.20)
project(ILCPL VERSION 0.1.0 LANGUAGES CXX)

# A source consumer does not inherit the standalone project's test defaults.
set(ilcpl_standalone OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
  set(ilcpl_standalone ON)
  include(CTest)
endif()
option(ILCPL_BUILD_TESTS "Build ILCPL's own tests" ${ilcpl_standalone})
option(ILCPL_BUILD_CONTRACT_TESTS "Test independent CMake build contracts" ${ilcpl_standalone})

option(ILCPL_DEVELOPER_TARGETS "Expose optional ILCPL maintenance targets" ${ilcpl_standalone})
if(ILCPL_DEVELOPER_TARGETS)
  include(cmake/developer.cmake)
endif()

add_library(ilcpl INTERFACE)
add_library(ilcpl::core ALIAS ilcpl)
target_include_directories(ilcpl INTERFACE "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>")
target_compile_features(ilcpl INTERFACE cxx_std_20)

# Only the SDK-independent core is exported. Embedded consumers opt in to
# installation rather than inheriting the standalone project's defaults.
option(ILCPL_INSTALL "Install the SDK-independent core package" ${ilcpl_standalone})
if(ILCPL_INSTALL)
  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)
  target_include_directories(ilcpl INTERFACE "$<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>")
  set_target_properties(ilcpl PROPERTIES EXPORT_NAME core)
  set(ilcpl_package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/ilcpl")
  configure_package_config_file(cmake/ilcpl-config.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config.cmake"
    INSTALL_DESTINATION "${ilcpl_package_dir}")
  write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config-version.cmake"
    VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
  install(TARGETS ilcpl EXPORT ilcplTargets)
  install(DIRECTORY include/ilcpl DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}" PATTERN "bindings" EXCLUDE)
  install(EXPORT ilcplTargets NAMESPACE ilcpl:: FILE ilcpl-targets.cmake
    DESTINATION "${ilcpl_package_dir}")
  install(FILES "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/ilcpl-config-version.cmake" DESTINATION "${ilcpl_package_dir}")
  install(FILES LICENSE DESTINATION "${CMAKE_INSTALL_DATADIR}/licenses/ilcpl")
endif()

# When embedded, the enclosing project is responsible for enabling CTest.
if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
  add_executable(ilcpl_project_smoke tests/project_smoke.cpp)
  target_link_libraries(ilcpl_project_smoke PRIVATE ilcpl::core)
  add_test(NAME ilcpl.project_smoke COMMAND ilcpl_project_smoke)

  function(ilcpl_add_contract_test name)
    add_executable(ilcpl_${name} ${ARGN})
    target_link_libraries(ilcpl_${name} PRIVATE ilcpl::core)
    add_test(NAME ilcpl.${name} COMMAND ilcpl_${name})
    if(MSVC OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
      add_executable(ilcpl_${name}_no_runtime ${ARGN})
      target_link_libraries(ilcpl_${name}_no_runtime PRIVATE ilcpl::core)
      target_compile_definitions(ilcpl_${name}_no_runtime PRIVATE ILCPL_TEST_NO_RUNTIME=1)
      if(MSVC)
        target_compile_options(ilcpl_${name}_no_runtime PRIVATE /GR- /EHs-c-)
        target_compile_definitions(ilcpl_${name}_no_runtime PRIVATE _HAS_EXCEPTIONS=0)
      else()
        target_compile_options(ilcpl_${name}_no_runtime PRIVATE -fno-rtti -fno-exceptions)
      endif()
      add_test(NAME ilcpl.${name}_no_runtime COMMAND ilcpl_${name}_no_runtime)
    endif()
  endfunction()
  find_package(Python3 QUIET COMPONENTS Interpreter)
  if(Python3_Interpreter_FOUND)
    add_test(NAME ilcpl.doxygen_markdown_tools
      COMMAND "${Python3_EXECUTABLE}" -B -S "${CMAKE_CURRENT_SOURCE_DIR}/tests/documentation/test_doxygen_markdown.py")
  endif()
  ilcpl_add_contract_test(type_identity tests/type_identity.cpp tests/type_identity_other.cpp)
  ilcpl_add_contract_test(type_catalog tests/type_catalog.cpp)
  ilcpl_add_contract_test(type_names tests/type_names.cpp)
  ilcpl_add_contract_test(boundary_values tests/boundary_values.cpp)
  ilcpl_add_contract_test(conversions tests/conversions.cpp)
  ilcpl_add_contract_test(native_functions tests/native_functions.cpp)
  ilcpl_add_contract_test(native_object_functions tests/native_object_functions.cpp)
  ilcpl_add_contract_test(enum_invocation tests/enum_invocation.cpp)
  ilcpl_add_contract_test(overloads tests/overloads.cpp)
  ilcpl_add_contract_test(object_handles tests/object_handles.cpp)
  ilcpl_add_contract_test(native_objects tests/native_objects.cpp)
  ilcpl_add_contract_test(native_reference_returns tests/native_reference_returns.cpp)
  ilcpl_add_contract_test(native_ownership tests/native_ownership.cpp)
  ilcpl_add_contract_test(native_inheritance tests/native_inheritance.cpp)
  ilcpl_add_contract_test(native_classes tests/native_classes.cpp)
  ilcpl_add_contract_test(callables tests/callables.cpp)
  ilcpl_add_contract_test(shared_state tests/shared_state.cpp)
  if(ILCPL_BUILD_CONTRACT_TESTS)
    add_test(NAME ilcpl.build_contract
      COMMAND "${CMAKE_COMMAND}"
        "-DILCPL_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/build-contract"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/build_contract.cmake")
    set_tests_properties(ilcpl.build_contract PROPERTIES TIMEOUT 120)
    add_test(NAME ilcpl.install_contract
      COMMAND "${CMAKE_COMMAND}"
        "-DILCPL_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/install-contract"
        "-DGENERATOR=${CMAKE_GENERATOR}"
        "-DGENERATOR_PLATFORM=${CMAKE_GENERATOR_PLATFORM}"
        "-DGENERATOR_TOOLSET=${CMAKE_GENERATOR_TOOLSET}"
        "-DCXX_COMPILER=${CMAKE_CXX_COMPILER}"
        "-DCTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        "-DCONFIG=$<CONFIG>"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/cmake/install_contract.cmake")
    set_tests_properties(ilcpl.install_contract PROPERTIES TIMEOUT 120)
  endif()
endif()

# Optional initial Node-API reference binding. The core has no SDK dependency.
option(ILCPL_WITH_NODE "Build and test the optional Node-API binding" OFF)
if(ILCPL_WITH_NODE)
  if(NOT CMAKE_SYSTEM_NAME MATCHES "^(Linux|Darwin)$")
    message(FATAL_ERROR "The initial ILCPL Node addon build supports Linux and macOS only")
  endif()
  find_program(ILCPL_NODE_EXECUTABLE NAMES node REQUIRED)
  get_filename_component(ilcpl_node_real "${ILCPL_NODE_EXECUTABLE}" REALPATH)
  get_filename_component(ilcpl_node_bin "${ilcpl_node_real}" DIRECTORY)
  find_path(ILCPL_NODE_INCLUDE_DIR node_api.h HINTS "${ilcpl_node_bin}/../include/node" /usr/include/node REQUIRED)
  execute_process(COMMAND "${ILCPL_NODE_EXECUTABLE}" -p "Boolean(process.versions.v8 && Number(process.versions.napi) >= 8)"
    RESULT_VARIABLE ilcpl_node_status OUTPUT_VARIABLE ilcpl_node_capability OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET TIMEOUT 10)
  if(NOT ilcpl_node_status STREQUAL "0" OR NOT ilcpl_node_capability STREQUAL "true")
    message(FATAL_ERROR "ILCPL requires Node/V8 with Node-API 8 or later")
  endif()
  add_library(ilcpl_node INTERFACE)
  add_library(ilcpl::node ALIAS ilcpl_node)
  target_link_libraries(ilcpl_node INTERFACE ilcpl::core)
  target_include_directories(ilcpl_node SYSTEM INTERFACE "${ILCPL_NODE_INCLUDE_DIR}")
  target_compile_definitions(ilcpl_node INTERFACE NAPI_VERSION=8)
  if(ILCPL_BUILD_TESTS AND (NOT ilcpl_standalone OR BUILD_TESTING))
    function(ilcpl_add_node_test target)
      add_library(${target} MODULE tests/bindings/node_module.cpp)
      target_link_libraries(${target} PRIVATE ilcpl::node)
      set_target_properties(${target} PROPERTIES PREFIX "" SUFFIX ".node")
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
