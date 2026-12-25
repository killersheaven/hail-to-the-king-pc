# Native part of the Android build: SDL2 (shared) + the game as libmain.so.
# Configured by build.ps1 -Android / build-android.sh with the NDK's toolchain file:
#   -DSDL_SRC=<SDL2 source folder> -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-24
# JIT=OFF (default): the C translated on the PC (build/gen) is compiled in.
# JIT=ON: the self-building app. No game code is compiled in; at every launch the app
# translates the program on the player's disc and compiles it with the built-in TinyCC,
# as the PC one-click build does (runtime/jit.c).
cmake_minimum_required(VERSION 3.16)
project(hail_to_the_king_android C CXX)
set(SDL_SRC "" CACHE PATH "SDL2 source folder")
if(NOT EXISTS "${SDL_SRC}/CMakeLists.txt")
  message(FATAL_ERROR "SDL_SRC must point at the SDL2 source folder")
endif()
# Reproducible build paths: file names compiled into the libraries are relative to these
# short names, wherever the folders are, and debug information is left out.
get_filename_component(REPO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../../.. ABSOLUTE)
foreach(map "${REPO_DIR}=src" "${CMAKE_BINARY_DIR}=build" "${SDL_SRC}=SDL2" "${CMAKE_ANDROID_NDK}=ndk")
  add_compile_options("-ffile-prefix-map=${map}")       # the last match wins
endforeach()
add_link_options(-Wl,--strip-debug)

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL2_DISABLE_INSTALL ON CACHE BOOL "" FORCE)
add_subdirectory(${SDL_SRC} SDL)

set(GAME ${CMAKE_CURRENT_SOURCE_DIR}/..)
# our sources include <SDL2/SDL.h>: give them SDL's headers under an SDL2/ folder
file(COPY ${SDL_SRC}/include/ DESTINATION ${CMAKE_BINARY_DIR}/sdlinc/SDL2)

set(RT runtime.c hw.c bios_hle.c disc.c pvr.c dma.c maple.c aica.c aica_synth.c arm7.c coro.c interp.c
       render_gl.c upscale.c png.c textpatch.c respawn.c saveany.c iso9660.c sfd.c tm2x.c models.c hdfont.c touch.c perf.c platform_sdl.c)
list(TRANSFORM RT PREPEND ${GAME}/runtime/)
list(APPEND RT ${GAME}/../../kh-launcher/khl.c)     # the shared launcher
option(JIT "compile the game code at launch with the built-in TinyCC" OFF)
option(KH_DEVELOPER_TESTS "Allow internal smoke-test splash override (never enable for official builds)" OFF)
if(JIT)
  include(${GAME}/cmake/jit_embed.cmake)
  jit_embed(${CMAKE_BINARY_DIR}/embedded.c ${GAME})
  set(GEN_SRC ${GAME}/runtime/jit.c ${CMAKE_BINARY_DIR}/embedded.c ${GAME}/recomp/recomp.c ${GAME}/third_party/tinycc/libtcc.c)
  set_source_files_properties(${GAME}/third_party/tinycc/libtcc.c PROPERTIES COMPILE_OPTIONS "-w")
  set(GEN_INC ${GAME}/recomp ${GAME}/third_party/tinycc)
else()
  file(GLOB GEN_SRC ${GAME}/build/gen/*.c)
  list(APPEND GEN_SRC ${GAME}/runtime/code_aot.c)
  set(GEN_INC ${GAME}/build/gen)
endif()
add_library(main SHARED ${RT} ${GEN_SRC})
target_include_directories(main PRIVATE ${GAME}/runtime ${GAME}/../../kh-launcher ${GEN_INC} ${GAME}/third_party/khronos ${CMAKE_BINARY_DIR}/sdlinc)
if(JIT)
  target_compile_definitions(main PRIVATE DC_JIT=1)
endif()
if(KH_DEVELOPER_TESTS)
  target_compile_definitions(main PRIVATE KH_DEVELOPER_TESTS=1)
endif()
# wrapping 32-bit arithmetic and type punning, as on the PC; no fused multiply-add, so the
# game's floating-point results match the PC build bit for bit
target_compile_options(main PRIVATE -O2 -fwrapv -fno-strict-aliasing -ffp-contract=off
  -Wno-unused-variable -Wno-unused-label -Wno-tautological-compare)
target_link_libraries(main PRIVATE SDL2 GLESv3 log android dl m)
