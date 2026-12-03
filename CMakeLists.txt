# swos - ReXGlue Recompiled Project
#
# The SDK package provides rexglue_project and the rexglue_setup_* functions.

cmake_minimum_required(VERSION 3.25)
project(swos LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (REXSDK_DIR)
  add_subdirectory("${REXSDK_DIR}" rexglue-sdk)
else ()
  find_package(rexglue 0.11.0 REQUIRED CONFIG)
endif ()
rexglue_project(swos OUTPUT_DIR generated/default)

# Host sources. src/main.cpp stays on the executable.
set(SWOS_HOST_SOURCES src/swos_hooks.cpp)

# OBJECT and never STATIC, an archive drops the REX_EXPORT symbols.
add_library(swos_common OBJECT ${SWOS_HOST_SOURCES})
rexglue_setup_host_library(swos_common)

if (WIN32)
  add_executable(swos WIN32 src/main.cpp)
else ()
  add_executable(swos src/main.cpp)
endif ()

rexglue_setup_target(swos)
target_link_libraries(swos PRIVATE swos_common)

# miniz (third_party/miniz, public domain): deflate and CRC-32 for the .XRP recordings.
add_library(swos_miniz OBJECT src/miniz_impl.c)
target_link_libraries(swos PRIVATE swos_miniz)
if (WIN32)
  target_link_libraries(swos PRIVATE bcrypt comdlg32)  # the import's SHA-1 and file dialog
endif ()

# Runtime config next to the exe: settings (swos.toml) and the SDL pad
# mappings. Copied only if missing, so local edits in the build folder stay.
# swos.toml gets the game folder written in; by default the repo's assets/.
set(SWOS_GAME_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/assets" CACHE PATH
    "Folder with the original game files (default.xex, data/, SWOS.xzp)")
file(TO_NATIVE_PATH "${SWOS_GAME_ROOT}" SWOS_GAME_ROOT_NATIVE)
configure_file(dist/swos.toml.in "${CMAKE_CURRENT_BINARY_DIR}/swos.toml" @ONLY)

set(SWOS_RUNTIME_FILES
    "${CMAKE_CURRENT_BINARY_DIR}/swos.toml"
    "${CMAKE_CURRENT_SOURCE_DIR}/dist/gamecontrollerdb.txt")
foreach (cfg ${SWOS_RUNTIME_FILES})
  get_filename_component(cfg_name "${cfg}" NAME)
  add_custom_command(TARGET swos POST_BUILD
    COMMAND ${CMAKE_COMMAND} -DSRC=${cfg}
            -DDST=$<TARGET_FILE_DIR:swos>/${cfg_name}
            -P ${CMAKE_CURRENT_SOURCE_DIR}/dist/copy_if_missing.cmake)
endforeach ()
