# SPDX-License-Identifier: MIT
# Builds with the SDK (tools/build.sh) or alone: tools/build.sh examples/06_own_hook
cmake_minimum_required(VERSION 3.22)
project(OwnHook LANGUAGES CXX)
if(NOT COMMAND gravityapi_add_mod)
  include("${GRAVITYAPI_SDK}/sdk/cmake/GravityAPI.cmake")
endif()
gravityapi_add_mod(OwnHook SOURCES Mod.cpp)
# The engine layer is source code, not part of the runtime's interface.
target_sources(OwnHook PRIVATE "${GRAVITYAPI_ROOT}/engine/src/Engine.cpp" "${GRAVITYAPI_ROOT}/core/src/World.cpp" "${GRAVITYAPI_ROOT}/core/src/Math.cpp")
target_include_directories(OwnHook PRIVATE "${GRAVITYAPI_ROOT}/engine/include" "${GRAVITYAPI_ROOT}/core/include" "${GRAVITYAPI_ROOT}/third_party")
