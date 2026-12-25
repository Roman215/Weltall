#pragma once

#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Text/MesCharacters.h"
#include "Text/MesFontSheet.h"
#include "Text/MessageOverrides.h"

#include <filesystem>
#include <memory>
#include <optional>

namespace Weltall
{
	class FGameLibrary;
	enum class EDiscEdition : uint8;
	enum class EDiscLanguage : uint8;

	/** The characters of the font an edition's discs in a language have. */
	WELTALLCORE_API const FMesCharacters& CharactersOf(EDiscEdition Edition, EDiscLanguage Language);

	/**
	 * The player's font sheet in Folder (Assets/font: font.tsv, font.png) for a font with Characters, none where neither is
	 * there; problems are reported.
	 */
	WELTALLCORE_API std::shared_ptr<const FMesFontSheet> FindFontSheet(const std::filesystem::path& Folder, const FMesCharacters& Characters, const FReportLine& Report);

	/** The player's messages below Folder (Assets/text), typed in the characters and measured with the widths of Sheet (none: the font's own, Characters); problems are reported. */
	WELTALLCORE_API std::shared_ptr<const FMessageOverrides> FindMessageOverrides(const std::filesystem::path& Folder, const FMesFontSheet* Sheet, const FMesCharacters& Characters,
		const FReportLine& Report);

	/**
	 * Gives every disc of Library the messages and font sheet of AssetsFolder, laid out as the game's Assets, as External
	 * assets gives them; why a disc cannot take them. For the tools that show the game without a player's settings.
	 */
	WELTALLCORE_API std::optional<FError> GiveTextMods(const FGameLibrary& Library, const std::filesystem::path& AssetsFolder, const FReportLine& Report);

	/** Saves the export's font sheet picture as Folder's original/font.png, unless a file has that name. */
	WELTALLCORE_API void SaveFontSheetPicture(const std::filesystem::path& Folder, const FRgbaPicture& Picture, const FReportLine& Report);
}
