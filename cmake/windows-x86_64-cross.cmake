#
# Modified by Claude Opus 5.6 on 2026-12-25.
#


set(CMAKE_SYSTEM_NAME Windows)
set(CMAKE_SYSTEM_PROCESSOR x86_64)

set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)

set(CMAKE_C_COMPILER_TARGET x86_64-w64-windows-gnu)
set(CMAKE_CXX_COMPILER_TARGET x86_64-w64-windows-gnu)

set(CMAKE_RC_COMPILER x86_64-w64-mingw32-windres)

# These are not CMAKE_<LANG>_FLAGS_INIT, because those are ignored if the build directory already exists.

# libstdc++ of mingw uses the emulated TLS, but clang uses the native one by default.
# std::promise, std::async and std::call_once cannot be linked without it.
add_compile_options(-femulated-tls)
add_link_options(-femulated-tls)

# clang picks libstdc++ of the win32 thread model, whose std::thread reads the handle after the thread is resumed.
# std::thread::join fails if the thread is finished before that. The posix one, which OpenCV uses too, is used instead.
# windows_dependency must contain libstdc++-6.dll and libgcc_s_seh-1.dll of the same directory.
file(GLOB MINGW_POSIX_DIR /usr/lib/gcc/x86_64-w64-mingw32/*-posix)
if (NOT MINGW_POSIX_DIR)
    message(FATAL_ERROR "libstdc++ of the posix thread model is not found! (g++-mingw-w64-x86-64-posix)")
endif ()
list(GET MINGW_POSIX_DIR -1 MINGW_POSIX_DIR)
foreach (DIR include/c++ include/c++/x86_64-w64-mingw32 include/c++/backward)
    add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-isystem${MINGW_POSIX_DIR}/${DIR}>)
endforeach ()
add_compile_options($<$<COMPILE_LANGUAGE:CXX>:-nostdinc++>)
add_link_options(-pthread -L${MINGW_POSIX_DIR})

set(CMAKE_FIND_ROOT_PATH /usr/x86_64-w64-mingw32)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
