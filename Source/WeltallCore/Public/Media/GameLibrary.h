#pragma once

#include "Media/DiscIdentification.h"
#include "Media/DiscLanguage.h"
#include "Media/Iso9660.h"
#include "Media/VoiceLanguage.h"
#include "Menu/MenuLanguage.h"

#include <filesystem>
#include <map>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	/** A file in the folder the game does not play from, or plays from with something missing, and why, in a player's words. */
	struct FLibraryNote
	{
		std::filesystem::path File;
		OptionsText::FWords Words;
		/** What the words' "{}"s are filled with. */
		std::vector<std::string> Values{};
		/** The game plays from it all the same. */
		bool bPlays = false;

		/** The note in the language the port's words show in. */
		WELTALLCORE_API std::string Text() const;
		/** In English, for the log. */
		WELTALLCORE_API std::string InEnglish() const;
	};

	/**
	 * The folder a setting names for the discs: a folder, or a disc image or sheet in it (a launcher may write the disc
	 * the player picked), in UTF-8 and maybe in quotes. Empty for an empty setting.
	 */
	WELTALLCORE_API std::filesystem::path ChosenDiscFolder(std::string_view Setting);

	/** The player's discs found in a folder, at most one per supported release and language, and what else the folder holds. */
	class FGameLibrary
	{
	public:
		/**
		 * Opens every disc image in the folder and its subfolders (.cue sheets, .chd files, and .bin, .iso or .img
		 * files no sheet names), hidden files and folders left out (IsHiddenFile), and keeps the ones it recognizes:
		 * of each release one in every language, a patched copy in place of an original in the same. What it cannot
		 * use, it notes: an image it cannot read, a disc of another game or release, a disc image of a kind it does not
		 * read, an original a patched copy replaces.
		 */
		WELTALLCORE_API static FGameLibrary Scan(const std::filesystem::path& Folder);

		/**
		 * Scan of several folders as one, each file once however the folders overlap: of two copies of a disc alike, the
		 * one in the earlier folder plays.
		 */
		WELTALLCORE_API static FGameLibrary Scan(std::span<const std::filesystem::path> Folders);

		/** The disc of a release, in the language played where it is there in it; null when the folder has none. */
		WELTALLCORE_API const FIso9660* Find(EDiscRelease Release) const;
		/**
		 * The game data played, of the edition played: the disc in the language played, else a translation's copy, else
		 * the original; of two alike the USA release's before the supported undub's. Number is one or two.
		 */
		WELTALLCORE_API const FIso9660* PlayableDisc(int32 Number) const;

		/** The language whose discs play where they are there; Automatic leaves it to the discs. */
		void SetLanguage(EDiscLanguage InLanguage) { Language = InLanguage; }
		/** The languages of the discs found, in EDiscLanguage's order. */
		WELTALLCORE_API std::vector<EDiscLanguage> Languages() const;
		/**
		 * The language the discs found play in: the one set where a disc is in it, otherwise the first disc's that plays
		 * by itself, a translation's before the USA release's and that before the Japanese release's; Automatic without a disc.
		 */
		WELTALLCORE_API EDiscLanguage PlayedLanguage() const;
		/** The edition the disc in that language is of. */
		WELTALLCORE_API EDiscEdition PlayedEdition() const;

		/** The file a release's disc was found in; empty when there is none. */
		WELTALLCORE_API std::filesystem::path FileOf(EDiscRelease Release) const;

		WELTALLCORE_API std::vector<EDiscRelease> Releases() const;

		const std::vector<FLibraryNote>& Notes() const { return LibraryNotes; }

		/**
		 * Takes the discs of a newer scan this library lacks, keeping its own (which the game may be reading) and the
		 * language they play in, and the newer scan's notes.
		 */
		WELTALLCORE_API void Adopt(FGameLibrary&& Newer);

	private:
		struct FFound
		{
			std::unique_ptr<FIso9660> Disc;
			std::filesystem::path File;
			/** A patched copy of its release (DiscIdentity's bPatched), which plays before the original. */
			bool bPatched = false;
			EDiscLanguage Language = EDiscLanguage::English;
		};

		/** Release's disc in the language InLanguage, else its patched copy, else the original; null for none. */
		const FFound* FindIn(EDiscRelease Release, EDiscLanguage InLanguage) const;
		/** The one FindIn's order gives among a disc's two releases of an edition, its number one or two; null for none. */
		const FFound* FindIn(EDiscEdition Edition, int32 Number, EDiscLanguage InLanguage) const;

		/** Each release's discs, at most one in each language, in the order they were found. */
		std::map<EDiscRelease, std::vector<FFound>> Discs;
		EDiscLanguage Language = EDiscLanguage::Automatic;
		std::vector<FLibraryNote> LibraryNotes;
	};
}
