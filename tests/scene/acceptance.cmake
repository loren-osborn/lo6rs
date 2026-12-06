# Run independent scene-tool processes against ordinary files. Use this build
# tree only; do not touch source fixtures or another compiler's outputs.
file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}/assets")
file(WRITE "${WORK}/assets/scout.asset" "sprite data\n")
file(WRITE "${WORK}/assets/ignored.txt" "not an asset\n")

# Helpers distinguish successful output, deliberate rejection, and text evidence.
function(run result)
  execute_process(COMMAND "${TOOL}" ${ARGN}
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT status STREQUAL "0")
    message(FATAL_ERROR "scene tool failed: ${ARGN}: ${status}: ${error}")
  endif()
  set(${result} "${output}" PARENT_SCOPE)
endfunction()
function(expect_failure)
  execute_process(COMMAND "${TOOL}" ${ARGN}
    RESULT_VARIABLE status OUTPUT_VARIABLE output ERROR_VARIABLE error)
  if(NOT status STREQUAL "1" OR error STREQUAL "")
    message(FATAL_ERROR "expected reported failure: ${ARGN}: ${status}: ${output}: ${error}")
  endif()
endfunction()
function(contains value expected)
  string(FIND "${value}" "${expected}" position)
  if(position EQUAL -1)
    message(FATAL_ERROR "expected '${expected}' in:\n${value}")
  endif()
endfunction()
set(assets "${WORK}/assets")
set(original "${WORK}/original.scene")
set(moved "${WORK}/moved.scene")

# Create the initial document and verify the ordinary reflected representation.
run(created new "${assets}" "${original}" scout.asset)
contains("${created}" "purged=0")
file(READ "${original}" text)
contains("${text}" [=["Scene" 0x00000001 {]=])
contains("${text}" [=["Actors" = [
        "Scene Actor" 0x00000002 {]=])
contains("${text}" [=["Scene Actor" 0x00000002;
    ];
    "Focus" = "Scene Actor" 0x00000002;]=])
contains("${text}" [=["Waypoints" = [
                [
                    [
                        2;
                        3;
                    ];
                ];
                [];
                [
                    [
                        5;
                        8;
                    ];
                ];
            ];]=])
set(old_position [=["Position" = [
                0;
                0;
            ];]=])
set(new_position [=["Position" = [
                7;
                -3;
            ];]=])
run(inspected inspect "${assets}" "${original}")
contains("${inspected}" "actors=2")
contains("${inspected}" "Scout position=0,0 waypoints=3 focused=1 generic=0 asset=scout.asset resident-before=0 payload=sprite data")
contains("${inspected}" "Scout position=0,0 waypoints=3 focused=1 generic=0 asset=scout.asset resident-before=1 payload=sprite data")
contains("${inspected}" "purged=1")
# Insert an earlier-sorting asset so the saved name resolves to a different
# runtime index on the next invocation.
file(WRITE "${assets}/aaa.asset" "other data\n")
run(edited move "${assets}" "${original}" "${moved}" 7 -3)
contains("${edited}" "purged=0")
run(inspected inspect "${assets}" "${moved}")
contains("${inspected}" "Scout position=7,-3 waypoints=3 focused=1 generic=0 asset=scout.asset resident-before=0 payload=sprite data")
file(READ "${moved}" actual)
string(REPLACE "${old_position}" "${new_position}" expected "${text}")
if(NOT actual STREQUAL expected)
  message(FATAL_ERROR "native edit changed unrelated data")
endif()
# Known and unknown classes with a future property: preserve the original
# graph identity order and opaque data while editing an inherited property.
foreach(kind known unknown)
  set(future "${WORK}/${kind}.scene")
  set(export "${WORK}/${kind}-edited.scene")
  string(REPLACE [=["Label" = "Scout";]=] "\"Label\" = \"Scout\";\n            \"Future field\" = [5;7;];" future_text "${text}")
  if(kind STREQUAL "unknown")
    string(REPLACE [=["Scene Actor"]=] [=["Future Actor"]=] future_text "${future_text}")
  endif()
  file(WRITE "${future}" "${future_text}")
  run(edited move "${assets}" "${future}" "${export}" 7 -3)
  contains("${edited}" "purged=0")
  file(READ "${export}" actual)
  string(REPLACE "${old_position}" "${new_position}" expected "${future_text}")
  if(NOT actual STREQUAL expected)
    message(FATAL_ERROR "future document lost data during ${kind} edit:\n${actual}")
  endif()
  run(inspected inspect "${assets}" "${export}")
  contains("${inspected}" "Scout position=7,-3 waypoints=3 focused=1 generic=1 asset=scout.asset resident-before=0 payload=sprite data")
endforeach()
# Errors must not silently write a new document or truncate an existing one.
set(rejected "${WORK}/rejected.scene")
file(WRITE "${rejected}" "keep me")
expect_failure(move "${assets}" "${original}" "${rejected}" 7oops 0)
expect_failure(move "${assets}" "${original}" "${rejected}" 9999999999999 0)
expect_failure(new "${assets}" "${rejected}" missing.asset)
expect_failure(inspect "${WORK}/missing" "${original}")
file(WRITE "${WORK}/broken.scene" "${text}unexpected")
expect_failure(move "${assets}" "${WORK}/broken.scene" "${rejected}" 1 2)
file(READ "${rejected}" retained)
if(NOT retained STREQUAL "keep me")
  message(FATAL_ERROR "failed operation overwrote destination")
endif()
# Lazy asset failure: edit without dereference succeeds, inspection fails.
file(WRITE "${assets}/scout.asset" "")
run(edited move "${assets}" "${original}" "${moved}" 1 2)
contains("${edited}" "purged=0")
expect_failure(inspect "${assets}" "${moved}")
file(REMOVE "${assets}/scout.asset")
expect_failure(inspect "${assets}" "${original}")
file(REMOVE_RECURSE "${WORK}")
