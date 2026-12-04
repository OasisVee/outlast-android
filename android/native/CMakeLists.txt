# libmain.so (Outlast Linux ELF64 + SysV AMD64 runtime + Clean-Room Cranelift ARM64 JIT)
# and libSDL2.so for arm64-v8a. Built via tools/build_android_so.sh.
cmake_minimum_required(VERSION 3.22)
project(outlast_android C CXX)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(OL_JIT_LIB "${ROOT}/jit/target/aarch64-linux-android/release/liboljit.a"
    CACHE FILEPATH "Cranelift ARM64 static library")

# SDL2 shared library (SDLActivity loads libSDL2.so)
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO ON CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_OPENGLES ON CACHE BOOL "" FORCE)
set(SDL_VULKAN OFF CACHE BOOL "" FORCE)
add_subdirectory("${ROOT}/third_party/SDL2-2.32.10-src" sdl2 EXCLUDE_FROM_ALL)

add_library(main SHARED
    "${CMAKE_CURRENT_SOURCE_DIR}/android_main.c"
    "${ROOT}/runtime/src/elf_loader.c"
    "${ROOT}/runtime/src/fmt_sysv.c"
    "${ROOT}/runtime/src/libc_bridge.c"
    "${ROOT}/runtime/src/media_bridge.c"
    "${ROOT}/runtime/src/sdl2_bridge.c"
    "${ROOT}/runtime/src/gl_bridge.c"
    "${ROOT}/runtime/src/gl_thunks.c"
)

target_include_directories(main PRIVATE
    "${ROOT}/runtime/src"
    "${ROOT}/third_party/SDL2-2.32.10-src/include"
)

# -fsigned-char: plain char is unsigned on ARM64 vs signed on x86-64.
target_compile_options(main PRIVATE
    -O2 -g -fPIC -D__ANDROID__ -D_GNU_SOURCE
    -fwrapv -fno-strict-aliasing -ffp-contract=off -fsigned-char
    -Wall -Wno-unused-function -Wno-unused-parameter -Wno-sign-compare
)

target_link_libraries(main PRIVATE
    SDL2
    "${OL_JIT_LIB}"
    GLESv3 EGL android log z m dl
)

target_link_options(main PRIVATE
    "-Wl,-z,max-page-size=16384"
    "-Wl,-z,noexecstack"
)
