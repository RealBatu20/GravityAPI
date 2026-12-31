# SPDX-License-Identifier: MIT
# GravityAPI SDK: the runtime mod and the examples. Configure with tools/build.sh (docs/getting-started/building.md).
cmake_minimum_required(VERSION 3.22)
project(GravityAPI VERSION 1.0.0 LANGUAGES CXX)
if(NOT ANDROID)
  message(FATAL_ERROR "Configure with the Android NDK toolchain: tools/build.sh. The tests on a computer are tools/test.sh.")
endif()
option(GRAVITYAPI_EXAMPLES "Build the example mods" ON)
include(sdk/cmake/GravityAPI.cmake)

add_library(gravityapi_core STATIC core/src/Commands.cpp core/src/Fields.cpp core/src/Math.cpp core/src/Motion.cpp core/src/World.cpp core/src/Zones.cpp)
target_include_directories(gravityapi_core PUBLIC core/include third_party)
target_compile_features(gravityapi_core PUBLIC cxx_std_20)
target_compile_options(gravityapi_core PRIVATE ${GRAVITYAPI_FLAGS})
add_library(GravityAPI::core ALIAS gravityapi_core)

add_library(gravityapi_engine STATIC engine/src/Engine.cpp)
target_include_directories(gravityapi_engine PUBLIC engine/include)
target_link_libraries(gravityapi_engine PUBLIC gravityapi_core)
target_compile_options(gravityapi_engine PRIVATE ${GRAVITYAPI_FLAGS})
add_library(GravityAPI::engine ALIAS gravityapi_engine)

gravityapi_add_mod(GravityAPI DIRECTORY runtime EXPORTS PLGetModRegistration GravityAPI_Get
  SOURCES runtime/src/Api.cpp runtime/src/Client.cpp runtime/src/Hooks.cpp runtime/src/Menu.cpp runtime/src/Mod.cpp runtime/src/Server.cpp)
target_link_libraries(GravityAPI PRIVATE GravityAPI::engine)

if(GRAVITYAPI_EXAMPLES)
  file(GLOB examples CONFIGURE_DEPENDS examples/*/CMakeLists.txt)
  foreach(e ${examples})
    get_filename_component(d ${e} DIRECTORY)
    add_subdirectory(${d})
  endforeach()
endif()
