cmake_minimum_required(VERSION 3.20)
project(outlast_host C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

set(ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(SDL2_SRC "${ROOT}/third_party/SDL2-2.32.10-src" CACHE PATH "SDL2 source dir")

set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_AUDIO ON CACHE BOOL "" FORCE)
set(SDL_VIDEO ON CACHE BOOL "" FORCE)
set(SDL_X11 ON CACHE BOOL "" FORCE)
set(SDL_OPENGL ON CACHE BOOL "" FORCE)
set(SDL_OPENGLES ON CACHE BOOL "" FORCE)
set(SDL_WAYLAND OFF CACHE BOOL "" FORCE)
set(SDL_PULSEAUDIO OFF CACHE BOOL "" FORCE)
set(SDL_PIPEWIRE OFF CACHE BOOL "" FORCE)
set(SDL_JACK OFF CACHE BOOL "" FORCE)
set(SDL_DBUS OFF CACHE BOOL "" FORCE)
set(SDL_IBUS OFF CACHE BOOL "" FORCE)
set(SDL_FCITX OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL2_SRC}" "${CMAKE_BINARY_DIR}/sdl2" EXCLUDE_FROM_ALL)

set(OLJIT_LIB "${ROOT}/jit/target/release/liboljit.a")

add_executable(outlast-host
    "${ROOT}/host/main.c"
    "${ROOT}/runtime/src/elf_loader.c"
    "${ROOT}/runtime/src/fmt_sysv.c"
    "${ROOT}/runtime/src/libc_bridge.c"
    "${ROOT}/runtime/src/media_bridge.c"
    "${ROOT}/runtime/src/sdl2_bridge.c"
    "${ROOT}/runtime/src/gl_bridge.c"
    "${ROOT}/runtime/src/gl_thunks.c"
)

target_include_directories(outlast-host PRIVATE
    "${ROOT}/runtime/src"
    "${SDL2_SRC}/include"
)

# PIE ensures host executable loads at 0x5555... leaving 0x400000..0x4300000 free for OLGame.x86_64!
target_compile_options(outlast-host PRIVATE -O2 -fPIE -Wall -Wno-unused-function -Wno-unused-parameter)
target_link_options(outlast-host PRIVATE -pie -Wl,--no-as-needed)

target_link_libraries(outlast-host PRIVATE
    SDL2-static
    "${OLJIT_LIB}"
    z m pthread dl
)
