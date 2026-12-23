# What the frontend has that knows nothing of its game: SDL itself, and on it the window, the player's devices, the sound's
# output and the GPU's resources (the library SdlKit), and the compilation of shaders (sdlkit_shader).
#
# The project that includes this sets SDLKIT_COMPILE_OPTIONS and SDLKIT_COMPILE_DEFINITIONS, which the library is compiled
# with, and SDLKIT_SHADER_FOLDERS, where its shaders find what they include.

set(SDLKIT "${CMAKE_CURRENT_LIST_DIR}")

if(APPLE)
	# Both before SDL's own project: turned on after it, Objective-C++ would take SDL's Objective-C files too.
	enable_language(OBJC)
	enable_language(OBJCXX)
endif()

# SDL 3, built from its release's source with the frontend and linked in.
include(FetchContent)
set(SDL_SHARED OFF CACHE BOOL "" FORCE)
set(SDL_STATIC ON CACHE BOOL "" FORCE)
set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
set(SDL_EXAMPLES OFF CACHE BOOL "" FORCE)
FetchContent_Declare(SDL3
	URL https://github.com/libsdl-org/SDL/releases/download/release-3.4.20/SDL3-3.4.20.tar.gz
	URL_HASH SHA256=f3bb06f55bed9557227a700af2ea62e49497ebdf58037732a731a5fb3ef8581f
	DOWNLOAD_EXTRACT_TIMESTAMP TRUE
	SYSTEM)
FetchContent_MakeAvailable(SDL3)
if(MSVC)
	# Its assertions would name the builder's folders in the program.
	target_compile_definitions(SDL3-static PRIVATE "SDL_FILE=\"\"")
endif()

include("${SDLKIT}/Shaders/Shaders.cmake")

file(GLOB_RECURSE SDLKIT_SOURCES CONFIGURE_DEPENDS "${SDLKIT}/*.cpp")
if(APPLE)
	# What only the system's own interface has.
	set(CMAKE_OBJCXX_STANDARD 20)
	list(APPEND SDLKIT_SOURCES "${SDLKIT}/WebFetch.mm")
	set_source_files_properties("${SDLKIT}/WebFetch.mm" PROPERTIES COMPILE_OPTIONS -fobjc-arc)
endif()
if(IOS)
	list(REMOVE_ITEM SDLKIT_SOURCES "${SDLKIT}/Vibration.cpp")
	list(APPEND SDLKIT_SOURCES "${SDLKIT}/Vibration.mm")
endif()
add_library(SdlKit STATIC ${SDLKIT_SOURCES})
target_include_directories(SdlKit PUBLIC "${SDLKIT}/..")
target_link_libraries(SdlKit PUBLIC SDL3::SDL3-static)
if(APPLE)
	# The web: WebFetch.mm.
	target_link_libraries(SdlKit PRIVATE "-framework Foundation")
endif()
if(APPLE AND NOT IOS)
	# Where a downloaded program really is: ProgramFolders.cpp.
	target_link_libraries(SdlKit PRIVATE "-framework CoreFoundation")
endif()
if(WIN32)
	# The dump a crash leaves: CrashReport.cpp; the web: WebFetchWindows.cpp.
	target_link_libraries(SdlKit PRIVATE dbghelp winhttp)
endif()
if(MSVC)
	# Taken from here before the linker comes to the system's: OlderWindows.cpp.
	target_link_options(SdlKit INTERFACE "/INCLUDE:__imp_CreateFile2")
endif()
target_compile_options(SdlKit PRIVATE ${SDLKIT_COMPILE_OPTIONS})
target_compile_definitions(SdlKit PRIVATE ${SDLKIT_COMPILE_DEFINITIONS})
sdlkit_shader(SdlKit "${SDLKIT}/Shaders/Fullscreen.hlsl" MainVS vs)
