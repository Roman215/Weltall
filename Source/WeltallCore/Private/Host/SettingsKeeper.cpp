#include "Host/SettingsKeeper.h"

#include "Foundation/WholeFiles.h"
#include "Foundation/WrittenText.h"

#include <span>
#include <utility>

namespace Weltall
{
	namespace
	{
		/**
		 * What changes without being written at once (the framing and the battle speed the game keeps, the options screen's
		 * changes while it is open) is written once it has rested this long.
		 */
		constexpr double UnsavedRestSeconds = 2.0;
	}

	std::optional<FPlayerSettings> ReadSettingsFile(const std::filesystem::path& File)
	{
		const auto Bytes = ReadWholeFile(File);
		if (!Bytes || !*Bytes || (*Bytes)->empty())
		{
			return std::nullopt;
		}
		return ReadPlayerSettings(WrittenText(**Bytes));
	}

	FSettingsKeeper::FSettingsKeeper(std::filesystem::path InFile, FReportLine InReport) : File(std::move(InFile)), Report(std::move(InReport))
	{
		if (std::optional<FPlayerSettings> Kept = ReadSettingsFile(File))
		{
			Current = std::move(*Kept);
		}
		else
		{
			Save();
		}
		Played = Current.Controls.ForGame(bJapaneseCommands);
	}

	FSettingsKeeper::~FSettingsKeeper()
	{
		SaveUnsaved();
	}

	void FSettingsKeeper::Take(const FPlayerSettings& Settings)
	{
		std::string DiscFolder = std::move(Current.DiscFolder);
		Current = Settings;
		Current.DiscFolder = std::move(DiscFolder);
		Played = Current.Controls.ForGame(bJapaneseCommands);
	}

	void FSettingsKeeper::SetJapaneseCommands(bool bInJapaneseCommands)
	{
		if (bInJapaneseCommands == bJapaneseCommands)
		{
			return;
		}
		bJapaneseCommands = bInJapaneseCommands;
		Played = Current.Controls.ForGame(bJapaneseCommands);
		Tell();
	}

	void FSettingsKeeper::Tell() const
	{
		if (Changed)
		{
			Changed();
		}
	}

	void FSettingsKeeper::Change(const FPlayerSettings& Settings)
	{
		Take(Settings);
		Save();
		Tell();
	}

	void FSettingsKeeper::Follow(const FPlayerSettings& Settings)
	{
		Take(Settings);
		UnsavedFor = 0.0;
		Tell();
	}

	void FSettingsKeeper::KeepDiscFolder(const std::string& Folder)
	{
		Current.DiscFolder = Folder;
		Save();
		Tell();
	}

	void FSettingsKeeper::KeepGraphics(EGraphicsApi Graphics)
	{
		Current.Display.Graphics = Graphics;
		Save();
	}

	void FSettingsKeeper::KeepCameraOffsets(const FFieldCameraOffsets& Field, const FWorldMapCameraOffsets& WorldMap)
	{
		if (Field != Current.Camera || WorldMap != Current.WorldMapCamera)
		{
			Current.Camera = Field;
			Current.WorldMapCamera = WorldMap;
			UnsavedFor = 0.0;
		}
	}

	void FSettingsKeeper::KeepBattleSpeed(EBattleSpeed Speed)
	{
		if (Speed != Current.BattleSpeed)
		{
			Current.BattleSpeed = Speed;
			UnsavedFor = 0.0;
		}
	}

	void FSettingsKeeper::Advance(double Seconds)
	{
		if (!UnsavedFor)
		{
			return;
		}
		*UnsavedFor += Seconds;
		if (*UnsavedFor >= UnsavedRestSeconds)
		{
			Save();
		}
	}

	void FSettingsKeeper::SaveUnsaved()
	{
		if (UnsavedFor)
		{
			Save();
		}
	}

	void FSettingsKeeper::Save()
	{
		UnsavedFor.reset();
		const std::string Text = WritePlayerSettings(Current);
		const std::optional<FError> Failed = ReplaceWholeFile(File, std::span(reinterpret_cast<const uint8*>(Text.data()), Text.size()));
		if (Failed && Report)
		{
			Report(EReport::Error, "The settings are not kept: " + Failed->Message);
		}
	}
}
