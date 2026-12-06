# Write the standalone availability summary used by the GNU Make launcher.
# This runs after SDK detection and describes the configured build only.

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
