#pragma once

#include <filesystem>

namespace SdlKit
{
	/** The folder the program's own content is in: the program's, or its application bundle's resources. */
	std::filesystem::path ContentFolder();

	/** The folder the player sees the program in, and what they put beside it: on iOS, which shows them none, the app's documents. */
	std::filesystem::path ProgramFolder();

	/** The folder the user's own files of any program are under: the local application data on Windows, elsewhere the home. */
	std::filesystem::path UserFolder();
}
