# Builds the engine-agnostic core as a static library and runs its tests with CTest.
cmake_minimum_required(VERSION 3.25)
project(WeltallTests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/..")
set(CATCH2_DIR "${REPO_ROOT}/ThirdParty/Catch2")

# Visual Studio's own generator compiles a target's files one after another unless it is asked to share them out.
if(CMAKE_GENERATOR MATCHES "Visual Studio")
	add_compile_options(/MP8)
endif()

include("${REPO_ROOT}/Source/WeltallCore/WeltallCore.cmake")

add_library(Catch2 STATIC "${CATCH2_DIR}/catch_amalgamated.cpp")
target_include_directories(Catch2 SYSTEM PUBLIC "${CATCH2_DIR}")
target_compile_options(Catch2 PRIVATE ${WELTALL_LANGUAGE_OPTIONS})
target_compile_definitions(Catch2 PRIVATE ${WELTALL_LANGUAGE_DEFINITIONS})

file(GLOB_RECURSE TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/WeltallCore/*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/*.cpp")
add_executable(WeltallCoreTests ${TEST_SOURCES})
target_include_directories(WeltallCoreTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(WeltallCoreTests PRIVATE WeltallCore Catch2)
target_compile_options(WeltallCoreTests PRIVATE ${WELTALL_WARNINGS})
target_compile_definitions(WeltallCoreTests PRIVATE WELTALL_GAMES_DIR="${REPO_ROOT}/Games" WELTALL_STORY_DIR="${REPO_ROOT}/Content/Story"
	WELTALL_EXAMPLES_DIR="${REPO_ROOT}/Content/Examples" WELTALL_CORE_SOURCE_DIR="${REPO_ROOT}/Source/WeltallCore")
# Nearly every test includes this header, a third of what a test takes to compile: it is prepared once for all of them.
target_precompile_headers(WeltallCoreTests PRIVATE <catch_amalgamated.hpp>)

enable_testing()
include("${CATCH2_DIR}/Catch.cmake")
catch_discover_tests(WeltallCoreTests DISCOVERY_MODE PRE_TEST PROPERTIES SKIP_REGULAR_EXPRESSION "disc not found in Games/")

# Prints a disc map as the text a story document that makes a map of its own starts from (Tools/MapText.cpp).
add_executable(WeltallMapText "${CMAKE_CURRENT_SOURCE_DIR}/Tools/MapText.cpp")
target_link_libraries(WeltallMapText PRIVATE WeltallCore)
target_compile_options(WeltallMapText PRIVATE ${WELTALL_WARNINGS})
target_compile_definitions(WeltallMapText PRIVATE WELTALL_GAMES_DIR="${REPO_ROOT}/Games")

# Finds where the drawing order and the depth disagree, on the field, the world map and in battle (Tools/SortingAudit.cpp).
file(GLOB SORTING_AUDIT_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/SortingAudit*.cpp")
add_executable(WeltallSortingAudit ${SORTING_AUDIT_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/Support/PlayedGame.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/SortingAudit.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/Support/SortingDrawing.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/WorldMapSortingAudit.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/Support/BattleSortingAudit.cpp")
target_include_directories(WeltallSortingAudit PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(WeltallSortingAudit PRIVATE WeltallCore)
target_compile_options(WeltallSortingAudit PRIVATE ${WELTALL_WARNINGS})
target_compile_definitions(WeltallSortingAudit PRIVATE WELTALL_GAMES_DIR="${REPO_ROOT}/Games")

# Plays the game by machine, every map's scenes or on from a new game and saves, to find where it stops (Tools/StorySweep.cpp).
file(GLOB STORY_SWEEP_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tools/StorySweep*.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/StorySweep*.cpp")
add_executable(WeltallStorySweep ${STORY_SWEEP_SOURCES} "${CMAKE_CURRENT_SOURCE_DIR}/Support/PlayedGame.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/Support/StoryValues.cpp"
	"${CMAKE_CURRENT_SOURCE_DIR}/Support/XorShift32.cpp")
target_include_directories(WeltallStorySweep PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(WeltallStorySweep PRIVATE WeltallCore)
target_compile_options(WeltallStorySweep PRIVATE ${WELTALL_WARNINGS})
target_compile_definitions(WeltallStorySweep PRIVATE WELTALL_GAMES_DIR="${REPO_ROOT}/Games" WELTALL_STORY_DIR="${REPO_ROOT}/Content/Story"
	WELTALL_EXAMPLES_DIR="${REPO_ROOT}/Content/Examples")

