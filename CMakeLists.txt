cmake_minimum_required(VERSION 3.10)

# CMAKE_MSVC_RUNTIME_LIBRARY below picks the static CRT for every target,
# the C targets of external/SDL included. Under the 3.10 policy set CMake
# instead bakes /MD into the default C flags, and SDL then links against the
# DLL CRT.
cmake_policy(SET CMP0091 NEW)

project(ClassicAPI LANGUAGES C CXX RC)

# WoW.exe is x86, so the injected DLL must be x86 too — there is no valid
# 64-bit configure of this project. Fail here rather than let one through:
# a 64-bit build's first visible symptom is a static_assert deep in a
# struct-layout check, which reads as an unrelated code fault. An IDE that
# configures on its own (VS Code's CMake Tools picks an architecture from a
# scanned kit) can flip an existing build directory this way, which is what
# CMakePresets.json's `win32` preset exists to prevent.
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
    message(FATAL_ERROR
        "ClassicAPI builds 32-bit only. This configure uses "
        "${CMAKE_SIZEOF_VOID_P}-byte pointers. Delete the build directory, "
        "because CMake cannot switch platform in place. Then configure with "
        "`cmake --preset win32` or `cmake -B build -A Win32`.")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded")

# minhook's CMakeLists.txt declares `cmake_minimum_required(VERSION 3.0...3.5)`,
# which CMake 4.x flags as a deprecation warning every reconfigure. Bumping
# the minimum policy version here promotes its policy set to 3.10 without
# patching the vendored submodule.
set(CMAKE_POLICY_VERSION_MINIMUM 3.10)
add_subdirectory(external/minhook)

# SDL3, static, for gamepads (src/gamepad/). Only the joystick side is built:
# gamepad mapping, rumble, LED and battery state live in the joystick
# subsystem, HIDAPI gives the PlayStation / Switch drivers, and the sensor
# subsystem gives gyro and accelerometer. The helper window SDL needs for
# device notifications is in its core, not its video subsystem.
# SDL_ASSEMBLY is its SIMD code (blit, audio and pixel conversion paths);
# nothing gamepads reach uses it, and its nine compiler checks were most of
# SDL's configure time.
foreach(_sdl_off SDL_SHARED SDL_TEST_LIBRARY SDL_TESTS SDL_EXAMPLES SDL_INSTALL
                 SDL_AUDIO SDL_VIDEO SDL_GPU SDL_RENDER SDL_CAMERA SDL_HAPTIC
                 SDL_POWER SDL_DIALOG SDL_TRAY SDL_ASSEMBLY)
    set(${_sdl_off} OFF CACHE BOOL "" FORCE)
endforeach()
foreach(_sdl_on SDL_STATIC SDL_JOYSTICK SDL_HIDAPI SDL_SENSOR)
    set(${_sdl_on} ON CACHE BOOL "" FORCE)
endforeach()
# SDL's dynamic API (a jump table to every SDL function, so another SDL3.dll
# named by the SDL3_DYNAMIC_API environment variable can replace it) is on
# for every Windows build and can only be turned off in its header. It keeps
# all of SDL in the DLL (turning it off saves about 400 KB of video, render
# and GPU code that nothing calls), and lets that variable load a foreign DLL
# into the game. The patch turns it off for static builds; the submodule is
# set to ignore the resulting dirty state. (The surface and blit code that
# stays is reached from SDL's event subsystem, which gamepads need.)
find_package(Git REQUIRED)
set(_sdl_patch "${CMAKE_CURRENT_SOURCE_DIR}/cmake/patches/SDL-static-no-dynapi.patch")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${_sdl_patch}")
execute_process(
    COMMAND "${GIT_EXECUTABLE}" apply --reverse --check "${_sdl_patch}"
    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/external/SDL"
    RESULT_VARIABLE _sdl_patched OUTPUT_QUIET ERROR_QUIET)
if(NOT _sdl_patched EQUAL 0)
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" apply "${_sdl_patch}"
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/external/SDL"
        RESULT_VARIABLE _sdl_apply ERROR_VARIABLE _sdl_apply_error)
    if(NOT _sdl_apply EQUAL 0)
        message(FATAL_ERROR "Could not apply ${_sdl_patch} to external/SDL "
                            "(an SDL update moved the code it changes): ${_sdl_apply_error}")
    endif()
endif()
add_subdirectory(external/SDL EXCLUDE_FROM_ALL)

file(GLOB_RECURSE SOURCES CONFIGURE_DEPENDS "src/*.cpp")
file(GLOB_RECURSE HEADERS CONFIGURE_DEPENDS "src/*.h")

# Version derivation. Dev builds use a sentinel "newer than every
# plausible release" so addon-side `CLASSIC_API_VERSION >= X` gates
# always pass locally. CI release builds pass `-DCLASSICAPI_TAG=vX.Y.Z`,
# which drives BOTH the compiled `CLASSIC_API_VERSION` int AND the
# embedded addon's `## Version:` toc line (substituted in
# embed_resources.cmake). The on-disk source toc stays `## Version: DEV`;
# only the embedded copy is stamped, so a release build needs nothing
# but the flag — no source edit.
set(CLASSICAPI_VERSION_VALUE 99999999)
set(CLASSICAPI_VER_MAJOR 9999)
set(CLASSICAPI_VER_MINOR 99)
set(CLASSICAPI_VER_PATCH 99)
set(CLASSICAPI_TOC_VERSION "DEV")

set(CLASSICAPI_TAG
    ""
    CACHE STRING "Release tag like v1.2.3")

if(CLASSICAPI_TAG MATCHES "^v([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
  set(CLASSICAPI_VER_MAJOR "${CMAKE_MATCH_1}")
  set(CLASSICAPI_VER_MINOR "${CMAKE_MATCH_2}")
  set(CLASSICAPI_VER_PATCH "${CMAKE_MATCH_3}")
  math(EXPR CLASSICAPI_VERSION_VALUE
       "${CLASSICAPI_VER_MAJOR} * 10000 + ${CLASSICAPI_VER_MINOR} * 100 + ${CLASSICAPI_VER_PATCH}")
  set(CLASSICAPI_TOC_VERSION
      "${CLASSICAPI_VER_MAJOR}.${CLASSICAPI_VER_MINOR}.${CLASSICAPI_VER_PATCH}")
elseif(CLASSICAPI_TAG)
  message(
    FATAL_ERROR
      "Invalid CLASSICAPI_TAG: ${CLASSICAPI_TAG} (expected vMAJOR.MINOR.PATCH)"
  )
endif()

add_library(${PROJECT_NAME} SHARED
    ${SOURCES} ${HEADERS})

# Embed the addons under `src/embed/AddOns/`, `src/bindings/Bindings.xml` and
# the textures under `src/embed/Textures/` as RCDATA resources. The file-read
# hook in `src/addons/Embedded.cpp` serves the addon files when the engine
# asks for paths under `Interface\AddOns\<addon>\`, so the addons load even
# when the user doesn't have them on disk. `src/bindings/Inject.cpp` splices
# the bindings XML (our TARGETING-group additions) into the engine's
# `Interface\FrameXML\Bindings.xml` at load time. `src/texture/Builtin.cpp`
# serves each texture at its game path when no file has it.
include(cmake/embed_resources.cmake)
embed_resources(
    TARGET ${PROJECT_NAME}
    ADDONS_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/src/embed/AddOns"
    ADDONS "!!!ClassicAPI" "ClassicAPI_DebugTools" "ClassicAPI_EventTrace" "ClassicAPI_Replay"
           "ClassicAPI_DamageMeter" "Blizzard_SharedXML" "Blizzard_StaticPopup" "Blizzard_MicroMenu"
    ADDON_VERSION "${CLASSICAPI_TOC_VERSION}"
    BINDINGS_XML "${CMAKE_CURRENT_SOURCE_DIR}/src/bindings/Bindings.xml"
    TEXTURES_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/src/embed/Textures"
    OUT_DIR "${CMAKE_BINARY_DIR}/generated")

target_compile_definitions(
  ${PROJECT_NAME}
  PRIVATE CLASSICAPI_VERSION_VALUE=${CLASSICAPI_VERSION_VALUE})

# Stamp the PE VERSIONINFO resource from the same version components, so the
# DLL's file/product version (Explorer -> Properties -> Details) matches the
# CLASSIC_API_VERSION Lua global.
set(CLASSICAPI_VER_STRING
    "${CLASSICAPI_VER_MAJOR}.${CLASSICAPI_VER_MINOR}.${CLASSICAPI_VER_PATCH}.0")
set(CLASSICAPI_VERSION_RC "${CMAKE_BINARY_DIR}/generated/version.rc")
configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/version.rc.in"
    "${CLASSICAPI_VERSION_RC}"
    @ONLY)
target_sources(${PROJECT_NAME} PRIVATE "${CLASSICAPI_VERSION_RC}")

# The .def exports `Load` (VanillaFixes' post-injection entry point)
# undecorated so its GetProcAddress(module, "Load") resolves. See the
# loader-lock rationale in src/DllMain.cpp. Listed as a source so CMake emits
# a quoted /DEF: on every generator and relinks when the file changes.
target_sources(${PROJECT_NAME} PRIVATE src/ClassicAPI.def)

# ole32: COM (CoInitializeEx / CoCreateInstance / CoTaskMemFree) for the
# SAPI text-to-speech backend in src/voicechat/Tts.cpp. The SAPI GUIDs are
# instantiated in that TU via <initguid.h>, so no sapi.lib is needed.
# user32: Win32 clipboard API (OpenClipboard / SetClipboardData) for
# CopyToClipboard in src/clipboard/Copy.cpp.
# SDL3::SDL3-static carries its own system libraries (setupapi, winmm, imm32,
# version, cfgmgr32, ...) as interface dependencies.
target_link_libraries(${PROJECT_NAME} PRIVATE minhook SDL3::SDL3-static advapi32 ole32 user32)

target_include_directories(
  ${PROJECT_NAME} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
                          ${CMAKE_BINARY_DIR}/generated
                          external/minhook/include
                          external/rapidjson/include
                          external/unordered_dense/include
                          external/GamepadMotionHelpers)

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "ClassicAPI")

# Compile every source file as its own parallel job (MSBuild's MultiToolTask).
# Offsets.h and Game.h reach nearly every file, so an edit to either rebuilds
# the whole target. Without this, MSBuild compiles a project's files serially.
# /MP alone does not fix it here: /MP works only inside one batch of files with
# identical settings, and CMake gives each .cpp whose name repeats in another
# directory (21 Info.cpp, 6 Tooltip.cpp, ...) its own object path, so ~130
# files fell into one-file batches that ran one after another. Measured on a
# 24-core machine: a full rebuild went from 81 s (serial) to 38 s (/MP) to
# 12 s (MultiToolTask).
# SDL has the same repeated names (one SDL_sysjoystick.c per driver, ...).
set_target_properties(${PROJECT_NAME} SDL3-static PROPERTIES VS_GLOBAL_UseMultiToolTask true)

# C4414 is an inline-asm short jump that leaves its function: a label with the name
# of a function some header declares. MSVC then jumps to that function, not to the
# label. `jz abort` closed the client this way in 1.27.0 to 1.27.4.
target_compile_options(${PROJECT_NAME} PRIVATE $<$<COMPILE_LANGUAGE:CXX>:/we4414>)
set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /MT")
# /O1 optimizes for size: the code is mostly short glue around engine calls,
# and /O1 made the DLL 280 KB smaller than /O2 /Ob2 (link-time code generation,
# /GL + /LTCG, made it larger again). /Zi retains full debug info (source file +
# line numbers, locals, types) in a separate PDB WITHOUT disabling
# optimization; the symbols just live in ClassicAPI.pdb on the side. Feeds the
# linker's /DEBUG below.
set(CMAKE_CXX_FLAGS_RELEASE "/MT /O1 /DNDEBUG /Zi")
set(CMAKE_SHARED_LINKER_FLAGS
    # Two debug artifacts for triaging crashes from a SHIPPED DLL. Both are
    # published as release artifacts, match this exact build, and have no effect
    # on code layout:
    #   /MAP   -> build/Release/ClassicAPI.map: a text symbol->address table
    #             that resolves the `0001:offset` addresses in WoW's ERROR #132
    #             crash log back to functions by hand (no debugger/dump needed).
    #   /DEBUG -> build/Release/ClassicAPI.pdb: full symbols (paired with the
    #             compiler's /Zi) so WinDbg/x64dbg/VS produce a line-level
    #             symbolicated call stack from a crash dump. A SEPARATE file —
    #             it is NOT embedded in the DLL, only a small signature record
    #             linking the two is.
    # /DEBUG implicitly disables /OPT:REF and /OPT:ICF (dead-code strip +
    # identical-COMDAT fold); they are listed explicitly below so they stay ON
    # and the shipped DLL does not grow. (/OPT:ICF folds identical functions, so
    # a few map symbols share an address — harmless.)
    # The sections keep the standard layout: .text is read + execute only and
    # constants stay in a read-only .rdata. Nothing writes into this DLL's own
    # code; engine patches make their target writable themselves
    # (Common::PatchBytes).
    "/OPT:REF /OPT:ICF /NODEFAULTLIB:MSVCRT /MAP /DEBUG"
)
