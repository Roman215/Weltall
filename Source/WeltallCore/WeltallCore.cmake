# The engine-agnostic core as a static library, for the builds outside Unreal: the tests and the SDL frontend.
# Defines the WeltallCore target and, for the including project's own targets, WELTALL_LANGUAGE_OPTIONS,
# WELTALL_LANGUAGE_DEFINITIONS and WELTALL_WARNINGS.

set(WELTALL_CORE_DIR "${CMAKE_CURRENT_LIST_DIR}")

# The same constraints as Unreal's build: no exceptions, no RTTI, and warnings are errors.
if(MSVC)
	# CMake adds /EHsc by default; drop it rather than overriding it per target.
	string(REGEX REPLACE "/EH[a-z]+" "" CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS}")
	set(WELTALL_LANGUAGE_OPTIONS /EHs-c- /GR- /utf-8 /permissive-)
	set(WELTALL_LANGUAGE_DEFINITIONS _HAS_EXCEPTIONS=0)
	set(WELTALL_WARNINGS /W4 /WX)
else()
	set(WELTALL_LANGUAGE_OPTIONS -fno-exceptions -fno-rtti)
	set(WELTALL_LANGUAGE_DEFINITIONS "")
	set(WELTALL_WARNINGS -Wall -Wextra -Wpedantic -Wshadow -Werror)
endif()

file(GLOB_RECURSE WELTALL_CORE_SOURCES CONFIGURE_DEPENDS "${WELTALL_CORE_DIR}/Private/*.cpp")
add_library(WeltallCore STATIC ${WELTALL_CORE_SOURCES})
# As in Unreal's build, the module's own sources also see its private headers.
target_include_directories(WeltallCore PUBLIC "${WELTALL_CORE_DIR}/Public" PRIVATE "${WELTALL_CORE_DIR}/Private")
target_compile_options(WeltallCore PUBLIC ${WELTALL_LANGUAGE_OPTIONS} PRIVATE ${WELTALL_WARNINGS})
# Unreal's build exports the core's API from its module; built on its own, the core exports nothing.
target_compile_definitions(WeltallCore PUBLIC ${WELTALL_LANGUAGE_DEFINITIONS} WELTALLCORE_API=)

# RetroAchievements' own library, in C as its makers give it, which the game calls from one thread alone.
enable_language(C)
set(RCHEEVOS_DIR "${WELTALL_CORE_DIR}/../ThirdParty/Rcheevos")
file(GLOB_RECURSE RCHEEVOS_SOURCES CONFIGURE_DEPENDS "${RCHEEVOS_DIR}/src/*.c")
add_library(Rcheevos STATIC ${RCHEEVOS_SOURCES})
target_include_directories(Rcheevos SYSTEM PUBLIC "${RCHEEVOS_DIR}/include")
target_include_directories(Rcheevos PRIVATE "${RCHEEVOS_DIR}/src")
target_compile_definitions(Rcheevos PUBLIC RC_STATIC PRIVATE RC_NO_THREADS)
target_link_libraries(WeltallCore PRIVATE Rcheevos)
