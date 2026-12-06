# Supplemental log check: /WX and -Werror handle compiler diagnostics,
# but some driver warnings (notably MSVC D9025) need a separate check.
# Restrict matches to compiler-style prefixes, not package-manager messages,
# CMake developer warnings or GCC's informational ABI note. The Doxygen job
# has a separate diagnostic policy and does not run this checker.
function(lo6rs_find_compiler_warning log output)
  string(REGEX MATCH "(^|\n)[^\n]*:[ \t]+(command line[ \t]+)?[Ww]arning[ \t]+[CD][0-9][0-9][0-9][0-9]:[^\n]*" found "${log}")
  if(NOT found)
    string(REGEX MATCH "(^|\n)[^\n]*:[0-9]+(:[0-9]+)?:[ \t]+warning:[^\n]*" found "${log}")
  endif()
  if(NOT found)
    string(REGEX MATCH "(^|\n)[^\n]*(cc1plus|clang\\+\\+|g\\+\\+|clang|gcc)(-[0-9]+)?:[ \t]+warning:[^\n]*" found "${log}")
  endif()
  string(STRIP "${found}" found)
  set(${output} "${found}" PARENT_SCOPE)
endfunction()

function(lo6rs_require_clean_compiler_log log)
  lo6rs_find_compiler_warning("${log}" warning)
  if(warning)
    message(FATAL_ERROR "Compiler warning in strict build: ${warning}")
  endif()
endfunction()
