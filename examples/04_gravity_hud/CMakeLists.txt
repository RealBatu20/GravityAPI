# SPDX-License-Identifier: MIT
# Builds with the SDK (tools/build.sh) or alone: tools/build.sh examples/04_gravity_hud
cmake_minimum_required(VERSION 3.22)
project(GravityHud LANGUAGES CXX)
if(NOT COMMAND gravityapi_add_mod)
  include("${GRAVITYAPI_SDK}/sdk/cmake/GravityAPI.cmake")
endif()
gravityapi_add_mod(GravityHud SOURCES Mod.cpp)
