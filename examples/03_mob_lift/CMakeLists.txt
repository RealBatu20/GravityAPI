# SPDX-License-Identifier: MIT
# Builds with the SDK (tools/build.sh) or alone: tools/build.sh examples/03_mob_lift
cmake_minimum_required(VERSION 3.22)
project(MobLift LANGUAGES CXX)
if(NOT COMMAND gravityapi_add_mod)
  include("${GRAVITYAPI_SDK}/sdk/cmake/GravityAPI.cmake")
endif()
gravityapi_add_mod(MobLift SOURCES Mod.cpp)
