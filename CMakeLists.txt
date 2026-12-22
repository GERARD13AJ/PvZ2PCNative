cmake_minimum_required(VERSION 3.1)
cmake_policy(SET CMP0144 NEW)
cmake_policy(SET CMP0167 NEW)
project(PvZ-2-RE VERSION 0.0.1)

option(PVZ2NATIVE_BUILD_DIAGNOSTIC_TESTS "Build native diagnostics tests" OFF)
if(PVZ2NATIVE_BUILD_DIAGNOSTIC_TESTS)
    enable_testing()
endif()

include_directories(${PROJECT_SOURCE_DIR}/stb)

SET(SDL_STATIC ON CACHE BOOL "Enable SDL_STATIC" FORCE)
SET(SDL_SHARED OFF CACHE BOOL "Disable SDL_SHARED" FORCE)
SET(SDL_MMX OFF CACHE BOOL "Disable SDL_MMX" FORCE)
SET(SDL_SSE OFF CACHE BOOL "Disable SDL_SSE" FORCE)
SET(SDL_SSE2 OFF CACHE BOOL "Disable SDL_SSE2" FORCE)
SET(SDL_SSE3 OFF CACHE BOOL "Disable SDL_SSE3" FORCE)
SET(SDL_SSEMATH OFF CACHE BOOL "Disable SDL_SSEMATH" FORCE)
SET(SDL_3DNOW OFF CACHE BOOL "Disable SDL_3DNOW" FORCE)
SET(SDL_TEST OFF CACHE BOOL "Disable SDL_TEST" FORCE)
SET(SDL_TESTS OFF CACHE BOOL "Disable SDL_TESTS" FORCE)

add_subdirectory(glad/cmake)
glad_add_library(glad REPRODUCIBLE LOADER API egl=1.5 gl:compatibility=2.0)
add_subdirectory(zlib)
add_subdirectory(SDL)

# PvZ2 supports both armeabi-v7a (32-bit ARM) and arm64-v8a (64-bit AArch64).
set(DYNARMIC_FRONTENDS "A32;A64" CACHE STRING "Selects which frontends to enable" FORCE)
add_subdirectory(dynarmic)

add_subdirectory(pvz2native)
