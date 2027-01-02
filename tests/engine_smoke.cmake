# Scripted launch smoke test, driven by CTest.
#
# Required variables (passed with -D from the add_test command):
#   DARKMOD_EXE       full path to darkmod.x64(.exe) inside GAME_DIR
#   DARKMOD_GAME_DIR  the runtime directory (contains fms/, screenshots/, ...)
#   DARKMOD_SMOKE_MAP map to load, e.g. prologue9 (from the current newjob FM)
#   DARKMOD_SMOKE_TAA optional: ON also enables r_taa for this run (see below)
#
# The script loads one map, renders for 60 frames, regenerates the GLSL
# programs, forces a declaration reload (materials), writes a screenshot,
# lets the game run 20 more frames, then asks it to quit. It verifies the
# process exits on its own with status 0 and that a new screenshot was
# written after the reloads. This is a smoke test, not a pixel comparison.

foreach(required DARKMOD_EXE DARKMOD_GAME_DIR DARKMOD_SMOKE_MAP)
	if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
		message(FATAL_ERROR "engine_smoke: ${required} was not passed")
	endif()
endforeach()

set(screenshotDir "${DARKMOD_GAME_DIR}/screenshots")
file(GLOB oldScreenshots LIST_DIRECTORIES false "${screenshotDir}/*")

set(taaArgs)
if(DEFINED DARKMOD_SMOKE_TAA AND DARKMOD_SMOKE_TAA)
	# Also exercise the experimental TAA pass on a live map.
	list(APPEND taaArgs +set r_taa 1)
endif()

execute_process(
	COMMAND "${DARKMOD_EXE}"
			+set r_fullscreen 0
			${taaArgs}
			+map "${DARKMOD_SMOKE_MAP}"
			+wait 60
			+reloadGLSLprograms
			+wait 5
			+reloadDecls all
			+wait 5
			+screenshot
			+wait 20
			+quit
	WORKING_DIRECTORY "${DARKMOD_GAME_DIR}"
	TIMEOUT 300
	RESULT_VARIABLE result
	OUTPUT_QUIET
	ERROR_QUIET
)

if(NOT result STREQUAL "0")
	message(FATAL_ERROR "engine_smoke: engine run failed: ${result}\n"
			"See ${DARKMOD_GAME_DIR}/Darkmod.log for the engine log.")
endif()

file(GLOB newScreenshots LIST_DIRECTORIES false "${screenshotDir}/*")
list(LENGTH oldScreenshots oldCount)
list(LENGTH newScreenshots newCount)

if(newCount LESS_EQUAL oldCount)
	message(FATAL_ERROR "engine_smoke: the engine quit with status 0 but wrote no "
			"new screenshot in ${screenshotDir}. Loading '${DARKMOD_SMOKE_MAP}' probably "
			"did not reach a rendered frame.")
endif()

math(EXPR added "${newCount} - ${oldCount}")
message(STATUS "engine_smoke: loaded '${DARKMOD_SMOKE_MAP}', rendered, wrote ${added} screenshot(s), and quit")
