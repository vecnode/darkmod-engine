cmake_minimum_required(VERSION 3.16)

get_property(is_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT is_multi_config AND NOT CMAKE_BUILD_TYPE)
	# sometimes people build without specifying build type, then get surprised how slow it is...
	message(FATAL_ERROR "Set CMAKE_BUILD_TYPE to either Release or Debug")
endif()

if (UNIX)
	# we want debug symbols even with Release builds; enable the "good parts" of -ffast-math (which is not to be trusted)
	string(APPEND CMAKE_CXX_FLAGS_RELEASE_INIT "-g -fno-math-errno -fno-trapping-math -ffinite-math-only")
	string(APPEND CMAKE_C_FLAGS_RELEASE_INIT "-g -fno-math-errno -fno-trapping-math -ffinite-math-only")

	option(FORCE_COLORED_OUTPUT "Always produce ANSI-colored compiler warnings/errors (GCC/Clang only; esp. useful with ninja)." OFF)
	option(ASAN		"Enable GCC/Clang Adress Sanitizer (ASan)" OFF) # TODO: MSVC also supports this, somehow?
elseif(MSVC)
	set(CMAKE_CONFIGURATION_TYPES "Debug;Release" CACHE STRING "" FORCE)
endif()

option(TDM_THIRDPARTY_ARTEFACTS "Use prebuilt artefacts at thirdparty/artefacts?" ON)

# find ordinary cmake includes
list(APPEND CMAKE_MODULE_PATH "${CMAKE_SOURCE_DIR}/sys/cmake")

include(CMakeDependentOption)
include(ucm)
include(SvnVersion)
include(CheckCXXCompilerFlag)
include(CheckPIESupported)

project(darkmod VERSION 0.1.0)
# note: must be after project: https://gitlab.kitware.com/cmake/cmake/-/issues/14983
check_pie_supported()
if(TDM_THIRDPARTY_ARTEFACTS)
	include(thirdparty/use_artefacts.cmake)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)

cmake_dependent_option(WITH_TOOLS "Compile with Tools" ON "MSVC" OFF)
set(GAME_DIR "${PROJECT_SOURCE_DIR}/runtime" CACHE STRING "The directory where the game assets are stored")
option(COPY_EXE "Copy executable to GAME_DIR after build" ON)
option(ENABLE_TRACY "Enable tracy profiling support. Needs to be activated ingame by enabling the cvar com_enableTracing." ON)
set(DARKMOD_SMOKE_MAP "prologue9" CACHE STRING
		"Map loaded by the darkmod.smoke.map CTest entry (the local newjob FM's starting map)")
set(DARKMOD_GOLDEN_BASELINE "" CACHE FILEPATH
		"Optional baseline JPEG for darkmod.golden.map; the image is local test data and is not committed")
set(DARKMOD_GOLDEN_MAX_MAE "2.0" CACHE STRING
		"darkmod.golden.map: maximum allowed mean absolute channel difference (0-255 scale)")
set(DARKMOD_GOLDEN_MAX_BAD_FRACTION "0.01" CACHE STRING
		"darkmod.golden.map: maximum allowed fraction of pixels over the per-pixel channel threshold")

if (UNIX)
	# configure sensible warnings
	add_compile_options(
			-Wno-unknown-pragmas            # MSVC specific pragmas
			-Wno-unused-variable            # too many
			-Wno-unused-but-set-variable
			-Wno-sign-compare               # in particular, int/size_t conversions
			-Wno-format-security            # format string is often composed dynamically
			-Woverloaded-virtual            # almost-overriding virtual functions is dangerous for us
			-Wsuggest-override              # recommend using "override" keyword
	)
	CHECK_CXX_COMPILER_FLAG("-Wdangling-reference" cxx_has_Wdangling_reference)
	if(cxx_has_Wdangling_reference)
		set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Werror=dangling-reference")
	endif()

	# configure other compile options
	add_compile_options(
			-pipe
			-fno-strict-aliasing
			-fno-omit-frame-pointer         # crashdumps!
			-fmessage-length=0
			-fvisibility=hidden
			-std=c++17
	)
	# enable SSE2 if supported (mainly 32-bit x86)
	check_cxx_compiler_flag(-msse2 MSSE2_SUPPORTED)
	if (MSSE2_SUPPORTED)
		add_compile_options(-msse2)
	endif()

	# don't mess up math code with useless FMA "optimizations"
	# (https://gcc.gnu.org/bugzilla/show_bug.cgi?id=100839)
	# see also https://github.com/dhewm/dhewm3/commit/2521c3dfdb87c9261f69615ab7ecc241c1046bb4
	# and https://github.com/dhewm/dhewm3/issues/147
	# and https://github.com/RobertBeckebans/RBDOOM-3-BFG/issues/436#issuecomment-850930254 (and following)
	CHECK_CXX_COMPILER_FLAG("-ffp-contract=off" cxx_has_fp-contract)
	if(cxx_has_fp-contract)
		add_compile_options(-ffp-contract=off)
	endif()

	if(FORCE_COLORED_OUTPUT)
		if(CMAKE_COMPILER_IS_GNUCC)
		   add_compile_options (-fdiagnostics-color=always)
		else() # clang, probably
		   add_compile_options (-fcolor-diagnostics)
		endif ()
	endif ()

	if(ASAN)
		# if this doesn't work, ASan might not be available on your platform, don't set ASAN then..
		add_compile_options(-fsanitize=address)
	endif()

	# ensure threading support in X
	add_compile_definitions(XTHREADS)
elseif (MSVC)
	add_compile_definitions("WIN32" _WINDOWS
			_CRT_SECURE_NO_DEPRECATE
			_CRT_NONSTDC_NO_DEPRECATE
			_ALLOW_KEYWORD_MACROS
			NO_WARN_MBCS_MFC_DEPRECATION
			_MBCS
	)
	# disable certain warnings
	add_compile_options(/wd4127 /wd4458 /wd4267)
	add_compile_options(/MP /Gm-)
	ucm_add_flags(/GS- /Gy /Zi /GF /FC /Oi /Oy /Ot CONFIG Release)
	ucm_add_linker_flags(EXE /LARGEADDRESSAWARE /NXCOMPAT /SAFESEH:NO /STACK:16777216,16777216)
	set(MSSE2_SUPPORTED 1)
	if (CMAKE_SIZEOF_VOID_P EQUAL 4)
		add_compile_options(/arch:SSE2)
	endif()
	ucm_add_linker_flags(EXE "/DEBUG" CONFIG Release)
endif ()

add_executable(darkmod)

get_svn_revision(SVNVERSION)
configure_file("idlib/svnversion.cmake.h" "${PROJECT_SOURCE_DIR}/idlib/svnversion.h" @ONLY)

# Product identity comes from Git at build time. The upstream SVN stamp above
# remains for compatibility metadata and is not used as the displayed version.
set(DARKMOD_VERSION_FALLBACK "${PROJECT_VERSION}")
find_package(Git QUIET)
if(GIT_FOUND)
	set(DARKMOD_GIT_EXECUTABLE "${GIT_EXECUTABLE}")
else()
	set(DARKMOD_GIT_EXECUTABLE "")
endif()
set(DARKMOD_VERSION_SCRIPT "${CMAKE_SOURCE_DIR}/sys/cmake/DarkmodVersion.cmake")
set(DARKMOD_VERSION_ARGS
	"-DDARKMOD_GIT=${DARKMOD_GIT_EXECUTABLE}"
	"-DDARKMOD_SOURCE_DIR=${CMAKE_SOURCE_DIR}"
	"-DDARKMOD_VERSION_TEMPLATE=${CMAKE_SOURCE_DIR}/idlib/darkmod_version.cmake.h"
	"-DDARKMOD_VERSION_OUTPUT=${CMAKE_SOURCE_DIR}/idlib/darkmod_version.h"
	"-DDARKMOD_VERSION_FALLBACK=${DARKMOD_VERSION_FALLBACK}"
)
execute_process(
	COMMAND "${CMAKE_COMMAND}" ${DARKMOD_VERSION_ARGS} -P "${DARKMOD_VERSION_SCRIPT}"
	RESULT_VARIABLE DARKMOD_VERSION_CONFIGURE_RESULT
)
if(NOT DARKMOD_VERSION_CONFIGURE_RESULT EQUAL 0)
	message(FATAL_ERROR "Could not generate the darkmod version header")
endif()
add_custom_target(darkmod_version ALL
	COMMAND "${CMAKE_COMMAND}" ${DARKMOD_VERSION_ARGS} -P "${DARKMOD_VERSION_SCRIPT}"
	BYPRODUCTS "${PROJECT_SOURCE_DIR}/idlib/darkmod_version.h"
	COMMENT "Updating darkmod version from Git"
	VERBATIM
)
add_dependencies(darkmod darkmod_version)

# gather list of source files
ucm_add_dirs(
		"cm"
		"framework"
		"game"
		"idlib"
		"renderer"
		"sound"
		"tests"
		"ui"
		"tools/compilers"
		TO TDM_SOURCE_FILES RECURSIVE
)
# The standalone unit tests have their own executable and main(); they must not
# be compiled into the engine target.
ucm_remove_directories("tests/standalone" "tests/golden" FROM TDM_SOURCE_FILES)
ucm_add_dirs(
	"sys/renderdoc"
	TO TDM_SOURCE_FILES RECURSIVE
)
ucm_add_files(
	"sys/sys_local.cpp"
	"sys/sys_local.h"
	"sys/sys_public.h"
	"sys/sys_padinput.cpp"
	"sys/sys_padinput.h"
	"sys/sys_cpu.cpp"
	TO TDM_SOURCE_FILES
)

if (WITH_TOOLS)
	ucm_add_dirs("tools" TO TDM_SOURCE_FILES RECURSIVE)
	ucm_remove_files(
			"tools/guied/GEWindowWrapper_stub.cpp"
			FROM TDM_SOURCE_FILES
	)
else ()
	ucm_add_files("tools/guied/GEWindowWrapper_stub.cpp" TO TDM_SOURCE_FILES)
	# cross-platform debugger server
	ucm_add_files(
		tools/debugger/DebuggerBreakpoint.h
		tools/debugger/DebuggerBreakpoint.cpp
		tools/debugger/DebuggerServer.h
		tools/debugger/DebuggerServer.cpp
		tools/debugger/DebuggerScript.h
		tools/debugger/DebuggerScript.cpp
		tools/debugger/DebuggerMessages.h
		tools/debugger/debugger.cpp
		TO TDM_SOURCE_FILES
	)
	add_compile_definitions(NO_MFC)
endif ()

if (UNIX)
	ucm_add_dirs("sys/linux" "sys/posix" TO TDM_SOURCE_FILES RECURSIVE)
	ucm_remove_directories("idlib/sys/win32" FROM TDM_SOURCE_FILES)
	ucm_remove_files(
			"renderer/backend/qgl/glad_wgl.c"
			FROM TDM_SOURCE_FILES
	)
elseif (WIN32)
	ucm_add_dirs("sys/win32" TO TDM_SOURCE_FILES RECURSIVE)
	if (WITH_TOOLS)
		# MFC resources; without tools only IDI_ICON1 is used, and LoadIcon falls back to the default
		ucm_add_files("sys/win32/rc/doom.rc" TO TDM_SOURCE_FILES)
	endif ()
	ucm_remove_directories("idlib/sys/posix" FROM TDM_SOURCE_FILES)
	ucm_remove_files("renderer/backend/qgl/glad_glx.c" FROM TDM_SOURCE_FILES)
endif ()

# Keep disabled optional code and the generated event-dispatch include out of
# the standalone source list. Callbacks.cpp is included by Class.cpp.
ucm_remove_files(
		"game/gamesys/TypeInfo.cpp"
		"game/gamesys/TypeInfo_GenHelper.cpp"
		"game/gamesys/Callbacks.cpp"
		FROM TDM_SOURCE_FILES
)

target_sources(darkmod PRIVATE ${TDM_SOURCE_FILES})

if (MSVC)
	ucm_add_dirs("sys/msvc/natvis" TO TDM_NATVIS_FILES RECURSIVE ADDITIONAL_EXT "natvis")
	target_sources(darkmod INTERFACE ${TDM_NATVIS_FILES})
endif ()

# configure precompiled header
target_precompile_headers(darkmod PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:idlib/precompiled.h>")
set_source_files_properties(
	"sys/win32/win_shared.cpp"
	"framework/TracingEmbeddedSourceCode.cpp"
PROPERTIES SKIP_PRECOMPILE_HEADERS ON)


add_compile_definitions(
		"ExtLibs="
)
if (ENABLE_TRACY)
	add_compile_definitions(
			"$<$<CONFIG:RELEASE>:TRACY_ENABLE>"
			TRACY_DELAYED_INIT
			TRACY_MANUAL_LIFETIME
			TRACY_ON_DEMAND
			TRACY_NO_BROADCAST
			TRACY_ONLY_LOCALHOST
	)
endif()

if (CMAKE_SIZEOF_VOID_P EQUAL 8)
	set_target_properties(darkmod PROPERTIES OUTPUT_NAME "darkmod.x64")
else ()
	set_target_properties(darkmod PROPERTIES OUTPUT_NAME "darkmod.x86")
endif ()

# ffmpeg dep was compiled without -fPIC, so need to disable PIE on 64bit builds
set_target_properties(darkmod PROPERTIES POSITION_INDEPENDENT_CODE OFF)	# see also CMP0083

# use static runtime (except for glibc)
if (MSVC)
	set_property(TARGET darkmod PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU")
	target_link_libraries(darkmod -static-libgcc -static-libstdc++)
endif()

include_directories(
		"${PROJECT_SOURCE_DIR}"
		"${PROJECT_SOURCE_DIR}/idlib"
)

find_package(ZLIB REQUIRED CONFIG)
find_package(minizip REQUIRED CONFIG)
find_package(CURL REQUIRED CONFIG)
find_package(OpenAL REQUIRED CONFIG)
find_package(Ogg REQUIRED CONFIG)
find_package(Vorbis REQUIRED CONFIG)
find_package(JPEG REQUIRED CONFIG)
find_package(PNG REQUIRED CONFIG)
find_package(ffmpeg REQUIRED CONFIG)
find_package(pugixml REQUIRED CONFIG)
find_package(MbedTLS REQUIRED CONFIG)
find_package(glfw3 REQUIRED CONFIG)
find_package(doctest REQUIRED CONFIG)
find_package(tracy REQUIRED CONFIG)

target_link_libraries(darkmod
		ZLIB::ZLIB
		minizip::minizip
		CURL::libcurl
		OpenAL::OpenAL
		vorbis::vorbis
		Ogg::ogg
		JPEG::JPEG
		PNG::PNG
		ffmpeg::ffmpeg
		glfw
		pugixml::pugixml
		doctest::doctest
		tracy::tracy
)

if (WIN32)
	target_compile_definitions(darkmod PRIVATE WINVER=0x0A00 _WIN32_WINNT=0x0A00 NTDDI_VERSION=0x0A000000)
	target_link_libraries(darkmod ws2_32 iphlpapi winmm bcrypt dinput8 dbghelp shcore)
	set_target_properties(darkmod PROPERTIES WIN32_EXECUTABLE TRUE)
elseif (UNIX)
	target_link_libraries(darkmod pthread dl stdc++fs X11 Xext Xxf86vm)

	if(ASAN)
		target_link_libraries(darkmod -fsanitize=address)
	endif()

	# strip debug symbols from executable and put them into a separate symbols file
	add_custom_command(
			TARGET darkmod POST_BUILD
			COMMAND objcopy --only-keep-debug "$<TARGET_FILE:darkmod>" "$<TARGET_FILE:darkmod>.debug"
	)
	add_custom_command(
			TARGET darkmod POST_BUILD
			COMMAND strip --strip-debug --strip-unneeded "$<TARGET_FILE:darkmod>"
	)
	add_custom_command(
			TARGET darkmod POST_BUILD
			COMMAND objcopy "--add-gnu-debuglink=$<TARGET_FILE:darkmod>.debug" "$<TARGET_FILE:darkmod>"
	)
endif ()

if (COPY_EXE)
	# copy produced executable to the ignored local runtime directory
	add_custom_command(
			TARGET darkmod POST_BUILD
			COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:darkmod> "${GAME_DIR}"
			COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/glprogs" "${GAME_DIR}/glprogs"
			COMMAND ${CMAKE_COMMAND} -E copy_directory "${PROJECT_SOURCE_DIR}/game/nightglass/assets" "${GAME_DIR}"
	)
	if (UNIX)
		add_custom_command(
				TARGET darkmod POST_BUILD
				COMMAND ${CMAKE_COMMAND} -E copy $<TARGET_FILE:darkmod>.debug "${GAME_DIR}"
		)
	endif()
endif ()

# ---------------------------------------------------------------------------
# Local regression harness
# ---------------------------------------------------------------------------
# There is no hosted CI for this repository. These tests are run by hand:
#   ctest --test-dir build/windows -C Release --output-on-failure
# `darkmod.unit` needs no game assets. `darkmod.runTests` launches the engine
# from GAME_DIR so the runtime installed there is used; it requires COPY_EXE
# (the default) and a runtime with the normal base files.
include(CTest)

if (BUILD_TESTING)
	add_executable(darkmod_tests
			tests/standalone/doctest_main.cpp
			tests/standalone/CampaignPlan_tests.cpp
			tests/standalone/TaaJitter_tests.cpp
	)
	target_include_directories(darkmod_tests PRIVATE
			"${PROJECT_SOURCE_DIR}/game/Missions"
			"${PROJECT_SOURCE_DIR}/renderer/backend/stages"
	)
	target_link_libraries(darkmod_tests PRIVATE doctest::doctest)
	target_compile_features(darkmod_tests PRIVATE cxx_std_17)
	set_target_properties(darkmod_tests PROPERTIES OUTPUT_NAME "darkmod_tests")
	add_test(NAME darkmod.unit COMMAND $<TARGET_FILE:darkmod_tests>)
	set_tests_properties(darkmod.unit PROPERTIES LABELS "unit")
	if (MSVC)
		set_property(TARGET darkmod_tests PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	endif ()

	add_executable(darkmod_image_diff tests/golden/image_diff.c)
	target_link_libraries(darkmod_image_diff PRIVATE JPEG::JPEG)
	set_target_properties(darkmod_image_diff PROPERTIES OUTPUT_NAME "darkmod_image_diff")
	if (MSVC)
		set_property(TARGET darkmod_image_diff PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	endif ()

	if (COPY_EXE)
		add_test(NAME darkmod.runTests
				COMMAND "${GAME_DIR}/$<TARGET_FILE_NAME:darkmod>" +runTestsAndExit
				WORKING_DIRECTORY "${GAME_DIR}"
		)
		set_tests_properties(darkmod.runTests PROPERTIES
				LABELS "engine"
				TIMEOUT 1800
		)

		# The scripted launch smoke needs a real mission. Only register it when
		# the local runtime has the newjob FM, whose starting map is the default
		# DARKMOD_SMOKE_MAP. It is skipped on machines without the official assets.
		if (EXISTS "${GAME_DIR}/fms/newjob/newjob.pk4")
			add_test(NAME darkmod.smoke.map
					COMMAND ${CMAKE_COMMAND}
							"-DDARKMOD_EXE=${GAME_DIR}/$<TARGET_FILE_NAME:darkmod>"
							"-DDARKMOD_GAME_DIR=${GAME_DIR}"
							"-DDARKMOD_SMOKE_MAP=${DARKMOD_SMOKE_MAP}"
							-P "${PROJECT_SOURCE_DIR}/tests/engine_smoke.cmake"
			)
			set_tests_properties(darkmod.smoke.map PROPERTIES
					LABELS "engine;smoke"
					TIMEOUT 360
					RUN_SERIAL TRUE
			)

			# Exercises the experimental TAA pass (r_taa 1) on the same map.
			add_test(NAME darkmod.smoke.taa
					COMMAND ${CMAKE_COMMAND}
							"-DDARKMOD_EXE=${GAME_DIR}/$<TARGET_FILE_NAME:darkmod>"
							"-DDARKMOD_GAME_DIR=${GAME_DIR}"
							"-DDARKMOD_SMOKE_MAP=${DARKMOD_SMOKE_MAP}"
							"-DDARKMOD_SMOKE_TAA=ON"
							-P "${PROJECT_SOURCE_DIR}/tests/engine_smoke.cmake"
			)
			set_tests_properties(darkmod.smoke.taa PROPERTIES
					LABELS "engine;smoke;taa"
					TIMEOUT 360
					RUN_SERIAL TRUE
			)

			# Optional golden-image comparison. The baseline is local test data
			# (a rendered official-asset frame is not committed); register the
			# test only when the owner points the cache variable at one.
			if (DARKMOD_GOLDEN_BASELINE AND EXISTS "${DARKMOD_GOLDEN_BASELINE}")
				add_test(NAME darkmod.golden.map
						COMMAND ${CMAKE_COMMAND}
								"-DDARKMOD_EXE=${GAME_DIR}/$<TARGET_FILE_NAME:darkmod>"
								"-DDARKMOD_GAME_DIR=${GAME_DIR}"
								"-DDARKMOD_SMOKE_MAP=${DARKMOD_SMOKE_MAP}"
								"-DDARKMOD_IMAGE_DIFF=$<TARGET_FILE:darkmod_image_diff>"
								"-DDARKMOD_GOLDEN_BASELINE=${DARKMOD_GOLDEN_BASELINE}"
								"-DDARKMOD_GOLDEN_MAX_MAE=${DARKMOD_GOLDEN_MAX_MAE}"
								"-DDARKMOD_GOLDEN_MAX_BAD_FRACTION=${DARKMOD_GOLDEN_MAX_BAD_FRACTION}"
								-P "${PROJECT_SOURCE_DIR}/tests/engine_smoke.cmake"
				)
				set_tests_properties(darkmod.golden.map PROPERTIES
						LABELS "engine;smoke;golden"
						TIMEOUT 360
						RUN_SERIAL TRUE
				)
			endif ()
		endif ()
	endif ()
endif ()
