# Builds the program for the Linux systems players have, whichever system it is built on: with this system's Clang, against Valve's
# Steam Runtime 3 SDK, which holds glibc 2.31 and the headers of all SDL looks for. STEAM_RUNTIME_SDK, in the environment, is the
# folder steam-runtime.sh unpacked it in. GCC 14's C++ library, which the code needs, goes into the program; the rest is asked of the
# system it runs on.
if(NOT EXISTS "$ENV{STEAM_RUNTIME_SDK}/usr/lib/gcc-14")
	message(FATAL_ERROR "STEAM_RUNTIME_SDK names no Steam Runtime 3 SDK: see Linux/steam-runtime.sh")
endif()
set(CMAKE_SYSTEM_NAME Linux)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_SYSROOT "$ENV{STEAM_RUNTIME_SDK}")
set(CMAKE_C_COMPILER clang)
set(CMAKE_CXX_COMPILER clang++)

set(GCC_14 "${CMAKE_SYSROOT}/usr/lib/gcc-14")
set(GCC_14_HEADERS "${GCC_14}/x86_64-linux-gnu/include/c++/14")
set(CMAKE_C_FLAGS_INIT "--gcc-install-dir=${CMAKE_SYSROOT}/usr/lib/gcc/x86_64-linux-gnu/10")
set(CMAKE_CXX_FLAGS_INIT "${CMAKE_C_FLAGS_INIT} -nostdinc++ -isystem ${GCC_14_HEADERS} -isystem ${GCC_14_HEADERS}/x86_64-linux-gnu")
set(CMAKE_EXE_LINKER_FLAGS_INIT "-L${GCC_14}/lib/gcc/x86_64-linux-gnu/14 -static-libstdc++ -static-libgcc -pthread")

# Programs that run in the build are this system's, all else the SDK's; so is what writes code for its Wayland.
set(WAYLAND_SCANNER "${CMAKE_SYSROOT}/wayland-scanner" CACHE FILEPATH "")
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_PACKAGE ONLY)
set(ENV{PKG_CONFIG_SYSROOT_DIR} "${CMAKE_SYSROOT}")
set(ENV{PKG_CONFIG_LIBDIR} "${CMAKE_SYSROOT}/usr/lib/x86_64-linux-gnu/pkgconfig:${CMAKE_SYSROOT}/usr/share/pkgconfig")
