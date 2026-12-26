# Shaders compiled as the program builds and kept in it: HLSL to SPIR-V for Vulkan, and that SPIR-V to MSL for Metal, which
# compiles it on the player's device. Both tools come with the Vulkan SDK.

set(SDLKIT_SHADER_EMBED "${CMAKE_CURRENT_LIST_DIR}/EmbedShader.cmake")
set(SDLKIT_SHADER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/Shaders")
file(MAKE_DIRECTORY "${SDLKIT_SHADER_OUTPUT}")

set(SDLKIT_SHADER_TOOL_HINTS "$ENV{VULKAN_SDK}/bin" "$ENV{VULKAN_SDK}/Bin")
find_program(SDLKIT_DXC dxc HINTS ${SDLKIT_SHADER_TOOL_HINTS} REQUIRED)
find_program(SDLKIT_SPIRV_CROSS spirv-cross HINTS ${SDLKIT_SHADER_TOOL_HINTS} REQUIRED)

set(SDLKIT_SHADER_INCLUDES)
set(SDLKIT_SHADER_INCLUDE_OPTIONS)
foreach(Folder "${CMAKE_CURRENT_LIST_DIR}" ${SDLKIT_SHADER_FOLDERS})
	file(GLOB Includes CONFIGURE_DEPENDS "${Folder}/*.ush" "${Folder}/*.hlsli")
	list(APPEND SDLKIT_SHADER_INCLUDES ${Includes})
	list(APPEND SDLKIT_SHADER_INCLUDE_OPTIONS -I "${Folder}")
endforeach()

# One stage of a shader (vs or ps, its entry point Entry, compiled with the definitions that follow) for Target: the header
# <Name><Entry>.h, which holds the arrays <Name><Entry>Spirv and <Name><Entry>Msl. The shader has Entry as SHADER_ENTRY, to
# name a stage by that is compiled in several versions. Metal's is compiled apart: it numbers
# the buffers the shaders read otherwise (SdlBindings.hlsli).
function(sdlkit_shader Target Source Entry Stage)
	get_filename_component(Name "${Source}" NAME_WE)
	set(Base "${SDLKIT_SHADER_OUTPUT}/${Name}${Entry}")
	set(Compile "${SDLKIT_DXC}" -nologo -T ${Stage}_6_0 -E ${Entry} -D SHADER_ENTRY=${Entry} -spirv -HV 2021 -WX ${SDLKIT_SHADER_INCLUDE_OPTIONS})
	foreach(Definition ${ARGN})
		list(APPEND Compile -D ${Definition}=1)
	endforeach()
	add_custom_command(
		OUTPUT "${Base}.h"
		COMMAND ${Compile} -Fo "${Base}.spv" "${Source}"
		COMMAND ${Compile} -D SDL_FOR_METAL=1 -Fo "${Base}.metal.spv" "${Source}"
		COMMAND "${SDLKIT_SPIRV_CROSS}" "${Base}.metal.spv" --msl --msl-version 20100 --msl-decoration-binding --output "${Base}.msl"
		COMMAND "${CMAKE_COMMAND}" -DNAME=${Name}${Entry} -DSPIRV=${Base}.spv -DMSL=${Base}.msl -DOUTPUT=${Base}.h -P "${SDLKIT_SHADER_EMBED}"
		DEPENDS "${Source}" ${SDLKIT_SHADER_INCLUDES} "${SDLKIT_SHADER_EMBED}"
		COMMENT "Compiling ${Name}.hlsl's ${Entry}"
		VERBATIM)
	target_sources(${Target} PRIVATE "${Base}.h")
	target_include_directories(${Target} PRIVATE "${SDLKIT_SHADER_OUTPUT}")
endfunction()
