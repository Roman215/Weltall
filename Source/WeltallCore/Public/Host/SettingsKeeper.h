#pragma once

#include "Foundation/Report.h"
#include "Game/PlayerSettings.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace Weltall
{
	/** The settings File keeps; none where there is no file, or an empty one. */
	WELTALLCORE_API std::optional<FPlayerSettings> ReadSettingsFile(const std::filesystem::path& File);

	/**
	 * The player's settings, kept as text in a file: read once, written whole (a new file put in the old one's place, so
	 * a write cut short leaves the old settings) whenever they change, and whatever is not written yet as the keeper goes.
	 */
	class FSettingsKeeper
	{
	public:
		/** Reads File. Where it keeps none, the defaults are written, so that the file lists every setting there is. */
		WELTALLCORE_API FSettingsKeeper(std::filesystem::path InFile, FReportLine InReport);
		WELTALLCORE_API ~FSettingsKeeper();
		FSettingsKeeper(const FSettingsKeeper&) = delete;
		FSettingsKeeper& operator=(const FSettingsKeeper&) = delete;

		const FPlayerSettings& Settings() const { return Current; }
		/** The player's controls as the game played reads them (FControlBindings::ForGame): what a host plays and shows buttons by. */
		const FControlBindings& PlayedControls() const { return Played; }
		/** Whether the game now played has the Japanese commands: whatever follows the settings is told where that changes. */
		WELTALLCORE_API void SetJapaneseCommands(bool bInJapaneseCommands);
		const std::filesystem::path& SettingsFile() const { return File; }

		/** Told after every change the player makes to the settings. */
		void SetChanged(std::function<void()> InChanged) { Changed = std::move(InChanged); }

		/**
		 * The player changed the settings: they are written at once and whatever follows them is told. The disc folder stays
		 * as KeepDiscFolder last kept it: the options screen's settings never change it.
		 */
		WELTALLCORE_API void Change(const FPlayerSettings& Settings);

		/**
		 * The player is changing the settings (the options screen is open): whatever follows them is told, and they are
		 * written once they have rested a moment, or as the options screen closes (Change).
		 */
		WELTALLCORE_API void Follow(const FPlayerSettings& Settings);

		/** The disc folder the player chose (UTF-8): written at once, and whatever follows the settings is told. */
		WELTALLCORE_API void KeepDiscFolder(const std::string& Folder);

		/** The graphics API the host turned to by itself: written at once. Nothing is told: the host knows. */
		WELTALLCORE_API void KeepGraphics(EGraphicsApi Graphics);

		/**
		 * The player's framing of the field and of the world map as the game has them now: kept, and written once the
		 * player has stopped moving the view for a moment. Nothing is told: the game is where they came from.
		 */
		WELTALLCORE_API void KeepCameraOffsets(const FFieldCameraOffsets& Field, const FWorldMapCameraOffsets& WorldMap);

		/** The battle speed as the player stepped it in a battle: kept, and written with the framing. Nothing is told. */
		WELTALLCORE_API void KeepBattleSpeed(EBattleSpeed Speed);

		/** Whether something has changed since the settings were last written, which Advance writes. */
		bool HasUnsaved() const { return UnsavedFor.has_value(); }
		/** Lets real time pass: what is not written yet is, once it has rested. */
		WELTALLCORE_API void Advance(double Seconds);
		/** Writes what is not written yet: before the system may end the program without a word. */
		WELTALLCORE_API void SaveUnsaved();

	private:
		/** Settings taken but for the disc folder. */
		void Take(const FPlayerSettings& Settings);
		void Save();
		void Tell() const;

		std::filesystem::path File;
		FReportLine Report;
		FPlayerSettings Current;
		FControlBindings Played;
		bool bJapaneseCommands = false;
		std::function<void()> Changed;
		/** Seconds since the settings last changed (the framing, the battle speed, the options screen's changes), while that is not written yet. */
		std::optional<double> UnsavedFor;
	};
}
