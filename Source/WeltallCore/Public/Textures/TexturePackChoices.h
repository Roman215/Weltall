#pragma once

#include "Foundation/Types.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/**
	 * The pack a file found below a textures folder belongs to (FFoundTextureFile::Within): the folder or zip at the
	 * folder's top, a zip's ".zip" left out, as the list of mods names it (FModItem::Name). Empty for a file at the top
	 * itself, which belongs to no pack.
	 */
	WELTALLCORE_API std::string_view TexturePackOf(std::string_view Within);

	/** Names of packs as the settings keep them on one line: separated by "|", the spaces about each left out, empty ones dropped. */
	WELTALLCORE_API std::vector<std::string> ReadPackNames(std::string_view Text);
	WELTALLCORE_API std::string WritePackNames(std::span<const std::string> Names);

	/** Whether Name is among Names, the case of their letters aside, as Windows' folder names are. */
	WELTALLCORE_API bool HasPackName(std::span<const std::string> Names, std::string_view Name);
}
