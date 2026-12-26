# The SDL frontend: the game through SDL3's windows, input, audio and GPU API, beside the Unreal one, on the same
# engine-agnostic core.
cmake_minimum_required(VERSION 3.25)
project(WeltallSdl LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The compiler's runtime goes into the program on Windows: nothing has to be installed for it, and its own library needs Windows 10.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
# Symbols for every build: they turn a player's crash report into source lines.
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT ProgramDatabase)

set(REPO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
include("${REPO_ROOT}/Source/WeltallCore/WeltallCore.cmake")

set(SDLKIT_COMPILE_OPTIONS ${WELTALL_LANGUAGE_OPTIONS} ${WELTALL_WARNINGS})
set(SDLKIT_COMPILE_DEFINITIONS ${WELTALL_LANGUAGE_DEFINITIONS})
set(SDLKIT_SHADER_FOLDERS "${REPO_ROOT}/Shaders/Private")
include("${CMAKE_CURRENT_SOURCE_DIR}/Kit/Kit.cmake")

file(GLOB_RECURSE FRONTEND_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.cpp")
list(REMOVE_ITEM FRONTEND_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/Private/Main.cpp")
add_library(WeltallSdlFrontend STATIC ${FRONTEND_SOURCES})
target_include_directories(WeltallSdlFrontend PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Private")
target_link_libraries(WeltallSdlFrontend PUBLIC WeltallCore SdlKit)
target_compile_options(WeltallSdlFrontend PRIVATE ${WELTALL_WARNINGS})

# The port's version, which every frontend shares.
set(PROJECT_SETTINGS "${REPO_ROOT}/Config/DefaultGame.ini")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SETTINGS}")
file(STRINGS "${PROJECT_SETTINGS}" WELTALL_VERSION REGEX "^ProjectVersion=")
string(REPLACE "ProjectVersion=" "" WELTALL_VERSION "${WELTALL_VERSION}")
target_compile_definitions(WeltallSdlFrontend PUBLIC WELTALL_VERSION="${WELTALL_VERSION}")

set(SHADERS "${CMAKE_CURRENT_SOURCE_DIR}/Shaders")
sdlkit_shader(WeltallSdlFrontend "${SHADERS}/ScreenDrawList.hlsl" MainVS vs)
sdlkit_shader(WeltallSdlFrontend "${SHADERS}/FieldPicture.hlsl" MainVS vs)
sdlkit_shader(WeltallSdlFrontend "${SHADERS}/FieldScene.hlsl" MainVS vs FIELD_SCENE_VERTEX)
# The versions of its pixel shader (FScenePixelShader), each for a target of one sample and of several.
foreach(SAMPLES IN ITEMS "" Multisampled)
	foreach(FILTERS IN ITEMS "" Filtered Upscaled)
		foreach(PICTURES IN ITEMS "" Replaced)
			set(DEFINITIONS FIELD_SCENE_PIXEL)
			if(SAMPLES)
				list(APPEND DEFINITIONS PER_SAMPLE_TEXELS)
			endif()
			if(FILTERS)
				list(APPEND DEFINITIONS FILTERED_TEXELS)
			endif()
			if(FILTERS STREQUAL "Upscaled")
				list(APPEND DEFINITIONS UPSCALED_TEXELS)
			endif()
			if(PICTURES)
				list(APPEND DEFINITIONS REPLACED_TEXELS)
			endif()
			sdlkit_shader(WeltallSdlFrontend "${SHADERS}/FieldScene.hlsl" Main${SAMPLES}${FILTERS}${PICTURES}PS ps ${DEFINITIONS})
		endforeach()
	endforeach()
endforeach()
sdlkit_shader(WeltallSdlFrontend "${SHADERS}/FieldScene.hlsl" MainDepthPS ps FIELD_SCENE_DEPTH)
sdlkit_shader(WeltallSdlFrontend "${SHADERS}/TextureUpscale.hlsl" DoublePS ps)
foreach(SHADER ScreenDrawList ScreenMovie FieldPicture SceneResolve Fill PictureStretch ScreenBlur BattlingTrails FieldScreenUnits TouchControls)
	sdlkit_shader(WeltallSdlFrontend "${SHADERS}/${SHADER}.hlsl" MainPS ps)
endforeach()
foreach(STEP Guide KeepColour Diagonals Rest Edges Blur Warp Display)
	sdlkit_shader(WeltallSdlFrontend "${SHADERS}/MovieUpscale.hlsl" ${STEP}PS ps)
endforeach()

foreach(PASS Lines Signal GlowAcross GlowDown Screen)
	sdlkit_shader(WeltallSdlFrontend "${SHADERS}/Crt.hlsl" ${PASS}PS ps)
endforeach()

set(APPLE_FILES "${CMAKE_CURRENT_SOURCE_DIR}/Apple")
if(IOS)
	set(APPLE_PLATFORM iOS)
else()
	set(APPLE_PLATFORM macOS)
endif()

# The licenses of what is linked into the program.
set(NOTICES "Weltall includes SDL (https://www.libsdl.org) and rcheevos (https://github.com/RetroAchievements/rcheevos), under these licenses.\n")
foreach(LICENSE LICENSE.txt src/hidapi/LICENSE-bsd.txt src/video/yuv2rgb/LICENSE)
	file(READ "${SDL3_SOURCE_DIR}/${LICENSE}" LICENSE_TEXT)
	string(APPEND NOTICES "\n---- SDL: ${LICENSE}\n\n${LICENSE_TEXT}")
endforeach()
file(READ "${RCHEEVOS_DIR}/LICENSE" LICENSE_TEXT)
string(APPEND NOTICES "\n---- rcheevos: LICENSE\n\n${LICENSE_TEXT}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt" CONTENT "${NOTICES}" @ONLY)

# The port's story documents and example scenes, which the program reads beside itself (in a bundle's resources on macOS and iOS),
# the notices, and a bundle's icons.
function(weltall_sdl_content TARGET)
	set(BESIDE "$<TARGET_FILE_DIR:${TARGET}>")
	set(FILES "${CMAKE_CURRENT_BINARY_DIR}/NOTICES.txt")
	get_target_property(BUNDLED ${TARGET} MACOSX_BUNDLE)
	if(APPLE AND BUNDLED)
		set(BESIDE "$<TARGET_BUNDLE_CONTENT_DIR:${TARGET}>")
		if(IOS)
			file(GLOB ICONS "${APPLE_FILES}/Icon*.png")
			list(APPEND FILES ${ICONS})
		else()
			string(APPEND BESIDE "/Resources")
			list(APPEND FILES "${APPLE_FILES}/Weltall.icns")
		endif()
	endif()
	foreach(FOLDER Story Examples)
		add_custom_command(TARGET ${TARGET} POST_BUILD VERBATIM
			COMMAND "${CMAKE_COMMAND}" -E copy_directory "${REPO_ROOT}/Content/${FOLDER}" "${BESIDE}/${FOLDER}")
	endforeach()
	add_custom_command(TARGET ${TARGET} POST_BUILD VERBATIM COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${FILES} "${BESIDE}")
endfunction()

add_executable(WeltallSdl "${CMAKE_CURRENT_SOURCE_DIR}/Private/Main.cpp")
target_link_libraries(WeltallSdl PRIVATE WeltallSdlFrontend)
target_compile_options(WeltallSdl PRIVATE ${WELTALL_WARNINGS})
if(MSVC)
	# With symbols the linker keeps what nothing uses unless told, and names the builder's folders in the program.
	target_link_options(WeltallSdl PRIVATE /DEBUG /OPT:REF /OPT:ICF /INCREMENTAL:NO /PDBALTPATH:%_PDB%)
	# Windows' newer dialogs, whose buttons are as wide as their words.
	target_link_options(WeltallSdl PRIVATE
		"/MANIFESTDEPENDENCY:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'")
endif()
# A windowed program on Windows; an application bundle on macOS and iOS.
set_target_properties(WeltallSdl PROPERTIES
	WIN32_EXECUTABLE TRUE
	MACOSX_BUNDLE TRUE
	MACOSX_BUNDLE_BUNDLE_NAME "Weltall"
	MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.roman215.weltall"
	MACOSX_BUNDLE_SHORT_VERSION_STRING "${WELTALL_VERSION}"
	MACOSX_BUNDLE_BUNDLE_VERSION "${WELTALL_VERSION}"
	MACOSX_BUNDLE_INFO_PLIST "${APPLE_FILES}/Info-${APPLE_PLATFORM}.plist")
weltall_sdl_content(WeltallSdl)

if(NOT IOS)
	# Renders the game's screens to PNG files without a window, for checking the frontend's drawing (Tools/RenderScreen.cpp).
	add_executable(WeltallSdlRender "${CMAKE_CURRENT_SOURCE_DIR}/Tools/RenderScreen.cpp")
	target_link_libraries(WeltallSdlRender PRIVATE WeltallSdlFrontend)
	target_compile_options(WeltallSdlRender PRIVATE ${WELTALL_WARNINGS})
	weltall_sdl_content(WeltallSdlRender)

	# The frontend's own logic, apart from the GPU and the devices.
	set(CATCH2_DIR "${REPO_ROOT}/ThirdParty/Catch2")
	add_library(Catch2 STATIC "${CATCH2_DIR}/catch_amalgamated.cpp")
	target_include_directories(Catch2 SYSTEM PUBLIC "${CATCH2_DIR}")
	target_compile_options(Catch2 PRIVATE ${WELTALL_LANGUAGE_OPTIONS})
	target_compile_definitions(Catch2 PRIVATE ${WELTALL_LANGUAGE_DEFINITIONS})
	file(GLOB TEST_SOURCES CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/*.cpp")
	add_executable(WeltallSdlTests ${TEST_SOURCES})
	target_link_libraries(WeltallSdlTests PRIVATE WeltallSdlFrontend Catch2)
	target_compile_options(WeltallSdlTests PRIVATE ${WELTALL_WARNINGS})
	enable_testing()
	include("${CATCH2_DIR}/Catch.cmake")
	catch_discover_tests(WeltallSdlTests DISCOVERY_MODE PRE_TEST)
endif()
