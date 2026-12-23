#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace Weltall
{
	/** A path as the player reads it: UTF-8, with the separators of their system. */
	inline std::string PathText(const std::filesystem::path& Path)
	{
		const std::u8string Name = std::filesystem::path(Path).make_preferred().u8string();
		return std::string(Name.begin(), Name.end());
	}

	/** The path UTF-8 text names. */
	inline std::filesystem::path TextPath(std::string_view Text)
	{
		return std::filesystem::path(std::u8string(Text.begin(), Text.end()));
	}
}
