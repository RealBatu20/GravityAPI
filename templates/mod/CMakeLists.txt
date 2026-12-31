cmake_minimum_required(VERSION 3.22)
project(@NAME@ LANGUAGES CXX)
# tools/build.sh of the SDK passes GRAVITYAPI_SDK
include("${GRAVITYAPI_SDK}/sdk/cmake/GravityAPI.cmake")
gravityapi_add_mod(@NAME@ SOURCES Mod.cpp)
