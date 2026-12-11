# PocketGames — offline 2D game collection. Copyright (c) 2026 MatyanKass. Apache-2.0.
cmake_minimum_required(VERSION 3.18)
project(PocketGames C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB PG_CORE  src/core/*.cpp)
file(GLOB PG_APP   src/app/*.cpp)
file(GLOB_RECURSE PG_GAMES src/games/*.cpp)

# Games register themselves through static objects, so they are an OBJECT library
# (a static .a would let the linker drop "unused" game files).
add_library(pg_engine OBJECT ${PG_CORE} ${PG_APP} ${PG_GAMES})
target_include_directories(pg_engine PUBLIC src)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(pg_engine PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

if(ANDROID)
  # ---- Android: one shared library loaded by NativeActivity ----
  # The glue is compiled straight into the shared library (not a static lib), so that
  # ANativeActivity_onCreate stays exported — NativeActivity looks it up by name at startup.
  set(GLUE_DIR ${ANDROID_NDK}/sources/android/native_app_glue)
  add_library(pocketgames SHARED src/platform/android/android_main.cpp src/platform/android/gles_backend.cpp
              ${GLUE_DIR}/android_native_app_glue.c $<TARGET_OBJECTS:pg_engine>)
  target_include_directories(pocketgames PRIVATE src ${GLUE_DIR})
  set_target_properties(pocketgames PROPERTIES LINK_FLAGS "-u ANativeActivity_onCreate")
  target_compile_options(pocketgames PRIVATE -Os -ffunction-sections -fdata-sections)
  target_link_options(pocketgames PRIVATE -Wl,--gc-sections)
  target_link_libraries(pocketgames android EGL GLESv3 log z)
else()
  find_package(ZLIB REQUIRED)
  target_link_libraries(pg_engine PUBLIC ZLIB::ZLIB)
  # ---- PC: headless runner (screenshots, scripted play) + tests ----
  add_executable(pg_desktop src/platform/desktop/desktop_main.cpp $<TARGET_OBJECTS:pg_engine>)
  target_include_directories(pg_desktop PRIVATE src)
  target_link_libraries(pg_desktop ZLIB::ZLIB)

  enable_testing()
  file(GLOB PG_TESTS tests/*.cpp)
  add_executable(pg_tests ${PG_TESTS} $<TARGET_OBJECTS:pg_engine>)
  target_include_directories(pg_tests PRIVATE src)
  target_link_libraries(pg_tests ZLIB::ZLIB)
  add_test(NAME all COMMAND pg_tests)
endif()

# Optional: check the phone renderer on PC through Mesa (needs libegl-dev, libgles-dev)
if(NOT ANDROID)
  find_library(EGL_LIB EGL)
  find_library(GLES_LIB GLESv2)
  if(EGL_LIB AND GLES_LIB)
    add_executable(pg_gles_check tools/gles_check.cpp src/platform/android/gles_backend.cpp $<TARGET_OBJECTS:pg_engine>)
    target_include_directories(pg_gles_check PRIVATE src)
    target_link_libraries(pg_gles_check ${EGL_LIB} ${GLES_LIB} ZLIB::ZLIB)
  endif()
endif()
