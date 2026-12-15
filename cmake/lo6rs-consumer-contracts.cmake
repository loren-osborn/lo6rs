# Independent source-consumer and GNU Make launcher tests.
# These spawn separate configurations and must not depend on project internals.

# Independent source consumer: no LO6RS archive, host-specific configuration and allocation.
if(lo6rs_testing)
  add_test(NAME lo6rs_source_consumer COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DCONFIG=$<CONFIG>" "-DGENERATOR=${CMAKE_GENERATOR}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DFLAGS=${CMAKE_CXX_FLAGS}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
    "-DCOMPILER_LAUNCHER=${CMAKE_CXX_COMPILER_LAUNCHER}"
    "-DSTRICT_WARNINGS=${LO6RS_WARNINGS_AS_ERRORS}"
    "-DWITH_DUKTAPE=${lo6rs_has_duktape}" "-DDUKTAPE_ABI=${LO6RS_DUKTAPE_DEBIAN_ABI}"
    "-DWITH_NCURSES=${LO6RS_WITH_NCURSES}" "-DNCURSES_ABI=${LO6RS_NCURSES_DEBIAN_ABI}"
    "-DANY_BACKEND=${lo6rs_any_backend}" "-DBOOST_DIR=${Boost_DIR}"
    "-DTOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE}"
    -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/source_consumer/run.cmake)
  set_tests_properties(lo6rs_source_consumer PROPERTIES RUN_SERIAL TRUE)
  if(CMAKE_GENERATOR MATCHES "Ninja|Makefiles")
    add_test(NAME lo6rs_consumer_launcher_contract COMMAND ${CMAKE_COMMAND}
      "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DGENERATOR=${CMAKE_GENERATOR}"
      "-DCOMPILER=${CMAKE_CXX_COMPILER}" "-DCONFIG=$<CONFIG>"
      -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts/consumer_launcher.cmake)
    set_tests_properties(lo6rs_consumer_launcher_contract PROPERTIES RUN_SERIAL TRUE)
  endif()
endif()

if(lo6rs_testing)
  # Only register the GNU-specific launcher contract when the executable is
  # really GNU Make; BSD make has different semantics.
  find_program(LO6RS_GNU_MAKE NAMES gmake make)
  if(LO6RS_GNU_MAKE)
    execute_process(COMMAND "${LO6RS_GNU_MAKE}" --version OUTPUT_VARIABLE make_version ERROR_QUIET)
    if(make_version MATCHES "GNU Make")
      add_test(NAME lo6rs_make_launcher COMMAND ${CMAKE_COMMAND}
        "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DSOURCE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
        "-DGNU_MAKE=${LO6RS_GNU_MAKE}" "-DCMAKE_CTEST_COMMAND=${CMAKE_CTEST_COMMAND}"
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/make_launcher/run.cmake)
      set_tests_properties(lo6rs_make_launcher PROPERTIES RUN_SERIAL TRUE)
    endif()
  endif()
endif()

if(lo6rs_testing AND lo6rs_explicit_modes AND NOT CMAKE_CROSSCOMPILING)
  add_test(NAME lo6rs_development_mode_contract COMMAND ${CMAKE_COMMAND}
    "-DBUILD_DIR=${CMAKE_CURRENT_BINARY_DIR}" "-DLO6RS_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}"
    "-DGENERATOR=${CMAKE_GENERATOR}" "-DCOMPILER=${CMAKE_CXX_COMPILER}"
    "-DPLATFORM=${CMAKE_GENERATOR_PLATFORM}" "-DTOOLSET=${CMAKE_GENERATOR_TOOLSET}"
    "-DCONFIG=$<CONFIG>" -P "${CMAKE_CURRENT_SOURCE_DIR}/tests/build_contracts/development_modes/run.cmake")
  set_tests_properties(lo6rs_development_mode_contract PROPERTIES RUN_SERIAL TRUE)
endif()
