# Writes a compiled shader's SPIR-V and MSL as C++ arrays: cmake -DNAME= -DSPIRV= -DMSL= -DOUTPUT= -P EmbedShader.cmake.

function(weltall_bytes File Variable)
	file(READ "${File}" Hex HEX)
	string(LENGTH "${Hex}" Length)
	math(EXPR Count "${Length} / 2")
	string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," Bytes "${Hex}")
	# Lines of 32 bytes keep the header readable in a diff.
	string(REGEX REPLACE "((0x..,){32})" "\\1\n\t" Bytes "${Bytes}")
	set(${Variable} "${Bytes}" PARENT_SCOPE)
	set(${Variable}Count ${Count} PARENT_SCOPE)
endfunction()

weltall_bytes("${SPIRV}" Spirv)
weltall_bytes("${MSL}" Msl)
file(WRITE "${OUTPUT}" "#pragma once\n\n// Made by the build from the shader's source; MSL text ends with a zero.\n\n"
	"inline constexpr unsigned char ${NAME}Spirv[${SpirvCount}] = {\n\t${Spirv}\n};\n\n"
	"inline constexpr unsigned char ${NAME}Msl[${MslCount} + 1] = {\n\t${Msl}0x00\n};\n")
