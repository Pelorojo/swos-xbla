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

# miniz (third_party/miniz, MIT): deflate and CRC-32 for the .XRP recordings.
add_library(swos_miniz OBJECT src/miniz_impl.c)
target_link_libraries(swos PRIVATE swos_miniz)
if (WIN32)
  target_link_libraries(swos PRIVATE bcrypt comdlg32)  # the import's SHA-1 and file dialog
endif ()

# The settings file the exe writes on its first start (Documents\SWOSX\SWOSX.toml, when there is
# none yet): dist/SWOSX.example.toml, built in as swos_default_toml.h.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/dist/SWOSX.example.toml" SWOS_DEFAULT_TOML)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_CURRENT_SOURCE_DIR}/dist/SWOSX.example.toml")
configure_file(src/swos_default_toml.h.in "${CMAKE_CURRENT_BINARY_DIR}/swos_default_toml.h" @ONLY)
target_include_directories(swos PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

# The executable's icon: the game's own TitleIcon.png from assets\ (64x64), wrapped into an .ico at
# build time by tools/png2ico.c. Like default.xex it comes from the player's copy of the game and is
# never part of this repository. Without it the exe simply has no icon.
set(SWOS_TITLE_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/TitleIcon.png")
if (WIN32 AND EXISTS "${SWOS_TITLE_ICON}")
  enable_language(RC)
  add_executable(swos_png2ico tools/png2ico.c)
  set_target_properties(swos_png2ico PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/tools")
  set(SWOS_ICO "${CMAKE_CURRENT_BINARY_DIR}/swos.ico")
  add_custom_command(OUTPUT "${SWOS_ICO}"
    COMMAND swos_png2ico "${SWOS_TITLE_ICON}" "${SWOS_ICO}"
    DEPENDS swos_png2ico "${SWOS_TITLE_ICON}"
    COMMENT "Icon from the game's TitleIcon.png")
  file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/swos_icon.rc" "1 ICON \"${SWOS_ICO}\"\n")
  target_sources(swos PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/swos_icon.rc")
  set_source_files_properties("${CMAKE_CURRENT_BINARY_DIR}/swos_icon.rc" PROPERTIES
                              OBJECT_DEPENDS "${SWOS_ICO}")
endif ()

# The SDL pad mappings next to the exe. Copied only if missing, so local edits stay.
add_custom_command(TARGET swos POST_BUILD
  COMMAND ${CMAKE_COMMAND} -DSRC=${CMAKE_CURRENT_SOURCE_DIR}/dist/gamecontrollerdb.txt
          -DDST=$<TARGET_FILE_DIR:swos>/gamecontrollerdb.txt
          -P ${CMAKE_CURRENT_SOURCE_DIR}/dist/copy_if_missing.cmake)
