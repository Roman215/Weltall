#include "Menu/MenuSoundPage.h"

#include "Menu/SettingsRows.h"

#include <algorithm>

namespace Weltall::SoundPage
{
	namespace
	{
		namespace Text = OptionsText::Sound;
		using SettingsRows::ChoiceName;
		using SettingsRows::Heading;
		using SettingsRows::OnOff;
		using SettingsRows::Shown;
		using SettingsRows::StepChoice;

		enum : int32 { VolumeHeading, Master, Music, Effects, Voices, Movies, OutputHeading, Output, InBackground, LanguageHeading, MenuWords, GameLanguage,
			Language, Subtitles, SubtitleSource, Count };

		/** A volume's step, in percent. */
		constexpr int32 VolumeStep = 10;

		struct FVolumeRow
		{
			const OptionsText::FRow& Words;
			int32 FSoundVolumes::*Volume;
		};

		/** The volumes' rows, from Master on. */
		const std::array<FVolumeRow, 5> VolumeRows{{
			{Text::Master, &FSoundVolumes::Master},
			{Text::Music, &FSoundVolumes::Music},
			{Text::Effects, &FSoundVolumes::Effects},
			{Text::VoiceVolume, &FSoundVolumes::Voices},
			{Text::Movies, &FSoundVolumes::Movies},
		}};

		/**
		 * A row showing what the game has where there is nothing to choose between, and in its help why: the cursor stops
		 * there for the help, and Left and Right change nothing.
		 */
		FSettingsRow Fixed(const OptionsText::FRow& Words, std::string_view Value, const OptionsText::FHelp& Help)
		{
			return {std::string(Words.Label), std::string(Value), OptionsText::Fill(Help)};
		}

		/** The discs give the voices of one language only. */
		bool OneLanguage(const FSoundSources& Sources)
		{
			return Sources.bJapaneseRelease || Sources.bEnglish != Sources.bUndub;
		}

		/** The discs give the game in more than one language. */
		bool ChoosesGame(const FSoundSources& Sources)
		{
			return Sources.Languages.Found.size() > 1;
		}

		/** Which of the rows above the page's row is: the game's language is left out where there is one to play in. */
		int32 Listed(int32 Row, const FSoundSources& Sources)
		{
			return Row >= GameLanguage && !ChoosesGame(Sources) ? Row + 1 : Row;
		}

		/** The language the player reads the game in. */
		EDiscLanguage TextLanguage(const FSoundSources& Sources)
		{
			return Sources.bJapaneseRelease ? EDiscLanguage::Japanese : Sources.Languages.Text();
		}

		bool Shows(const FSoundSources& Sources, EMenuLanguageChoice Choice)
		{
			return Choice == EMenuLanguageChoice::Automatic || ShowsMenuLanguage(static_cast<EMenuLanguage>(static_cast<uint8>(Choice) - 1), TextLanguage(Sources));
		}

		/** A menu language by its own name; one the game's font cannot write shows as Auto, which is how it reads. */
		std::string NameOf(EMenuLanguageChoice Choice, const FSoundSources& Sources)
		{
			return std::string(Choice == EMenuLanguageChoice::Automatic || !Shows(Sources, Choice) ? std::string_view(Text::AutoLanguage)
																								   : MenuLanguageNames[static_cast<std::size_t>(Choice) - 1]);
		}

		/** The language the discs play in from the next start: the player's where a disc is in it, else the one they play in now. */
		EDiscLanguage GameLanguageOf(const FPlayerSettings& Settings, const FSoundSources& Sources)
		{
			const std::vector<EDiscLanguage>& Found = Sources.Languages.Found;
			return std::find(Found.begin(), Found.end(), Settings.GameLanguage) != Found.end() ? Settings.GameLanguage : Sources.Languages.Played;
		}

		/** A disc's language by its own name, in the menus' words where their font cannot write it. */
		std::string NameOf(EDiscLanguage Language, const FSoundSources& Sources)
		{
			const auto Own = [](EMenuLanguage Named) { return std::string(MenuLanguageNames[static_cast<std::size_t>(Named)]); };
			switch (Language)
			{
			case EDiscLanguage::English:
				return Own(EMenuLanguage::English);
			case EDiscLanguage::Japanese:
				return ShowsMenuLanguage(EMenuLanguage::Japanese, TextLanguage(Sources)) ? Own(EMenuLanguage::Japanese) : std::string(Text::JapaneseDiscs);
			case EDiscLanguage::French:
				return Own(EMenuLanguage::French);
			case EDiscLanguage::Italian:
				return Own(EMenuLanguage::Italian);
			case EDiscLanguage::Spanish:
				return Own(EMenuLanguage::Spanish);
			case EDiscLanguage::Portuguese:
				return Own(EMenuLanguage::Portuguese);
			case EDiscLanguage::Russian:
				return ShowsMenuLanguage(EMenuLanguage::Russian, TextLanguage(Sources)) ? Own(EMenuLanguage::Russian) : std::string(Text::RussianDiscs);
			case EDiscLanguage::German:
				return Own(EMenuLanguage::German);
			case EDiscLanguage::Automatic:
			case EDiscLanguage::Other:
				break;
			}
			return std::string(Text::OtherLanguage);
		}

		/** Whether the player's discs and mods give the source's subtitles; Auto takes what is there. */
		bool Gives(const FSoundSources& Sources, EMovieSubtitleSource Source)
		{
			switch (Source)
			{
			case EMovieSubtitleSource::Undub:
				return Sources.bUndub;
			case EMovieSubtitleSource::PerfectWorks:
				return Sources.bPerfectWorksSubtitles;
			case EMovieSubtitleSource::ThisDisc:
				return Sources.bDiscSubtitles;
			default:
				return true;
			}
		}

		/** The one source of subtitles there is, or Automatic where the player has more to choose from. */
		EMovieSubtitleSource OnlySource(const FSoundSources& Sources)
		{
			EMovieSubtitleSource Only = EMovieSubtitleSource::Automatic;
			for (const EMovieSubtitleSource Source : {EMovieSubtitleSource::Undub, EMovieSubtitleSource::PerfectWorks, EMovieSubtitleSource::ThisDisc})
			{
				if (Gives(Sources, Source))
				{
					if (Only != EMovieSubtitleSource::Automatic)
					{
						return EMovieSubtitleSource::Automatic;
					}
					Only = Source;
				}
			}
			return Only;
		}
	}

	int32 RowCount(const FSoundSources& Sources)
	{
		const int32 End = Sources.bJapaneseRelease ? Subtitles : Sources.HasSubtitles() ? Count : SubtitleSource;
		return ChoosesGame(Sources) ? End : End - 1;
	}

	FSettingsRow Row(int32 Row, const FPlayerSettings& Settings, const FSoundSources& Sources, bool bDiscsPicked)
	{
		Row = Listed(Row, Sources);
		switch (Row)
		{
		case VolumeHeading:
			return Heading(Text::Volume);
		case OutputHeading:
			return Heading(Text::OutputHeading);
		case LanguageHeading:
			return Heading(Text::Language);
		case Output:
			return Shown(Text::Output, ChoiceName(Settings.SoundOutput, Text::OutputValues));
		case InBackground:
			return Shown(Text::InBackground, OnOff(Settings.Display.bSoundInBackground));
		case MenuWords:
			return Shown(Text::MenuLanguage, NameOf(Settings.MenuLanguage, Sources));
		case GameLanguage:
		{
			FSettingsRow Choice = Shown(Text::GameLanguage, NameOf(GameLanguageOf(Settings, Sources), Sources));
			const std::vector<EDiscLanguage>& Found = Sources.Languages.Found;
			if (std::find(Found.begin(), Found.end(), EDiscLanguage::Japanese) != Found.end())
			{
				Choice.Help = OptionsText::Fill(Text::GameLanguageJapanese);
			}
			return Choice;
		}
		case Language:
			if (Sources.bJapaneseRelease)
			{
				return Fixed(Text::Voices, Text::VoiceValues[2], Text::JapaneseRelease);
			}
			if (OneLanguage(Sources))
			{
				const auto& Why = bDiscsPicked ? (Sources.bEnglish ? Text::OnlyEnglishPicked : Text::OnlyJapanesePicked)
											   : (Sources.bEnglish ? Text::OnlyEnglish : Text::OnlyJapanese);
				return Fixed(Text::Voices, Text::VoiceValues[Sources.bEnglish ? 1 : 2], Why);
			}
			return Shown(Text::Voices, ChoiceName(Settings.VoiceLanguage, Text::VoiceValues));
		case Subtitles:
		{
			if (!Sources.HasSubtitles())
			{
				return Fixed(Text::Subtitles, Text::NoSubtitles, bDiscsPicked ? Text::NoSubtitlesPicked : Text::NoSubtitlesHelp);
			}
			FSettingsRow Choice = Shown(Text::Subtitles, ChoiceName(Settings.MovieSubtitles, Text::SubtitleValues));
			if (!Sources.bUndub)
			{
				Choice.Help = OptionsText::Fill(Sources.bDiscSubtitles ? Text::DiscSubtitles : Text::SubtitlesWithoutUndub);
			}
			return Choice;
		}
		case SubtitleSource:
		{
			if (const EMovieSubtitleSource Only = OnlySource(Sources); Only != EMovieSubtitleSource::Automatic)
			{
				return Fixed(Text::SubtitleSource, ChoiceName(Only, Text::SubtitleSourceValues), Text::OnlySource);
			}
			// A source picked before and gone since shows as Auto, which is how it plays.
			const EMovieSubtitleSource Source = Gives(Sources, Settings.MovieSubtitleSource) ? Settings.MovieSubtitleSource : EMovieSubtitleSource::Automatic;
			FSettingsRow Choice = Shown(Text::SubtitleSource, ChoiceName(Source, Text::SubtitleSourceValues));
			if (!Sources.bPerfectWorksSubtitles)
			{
				Choice.Help = OptionsText::Fill(Text::DiscSources);
			}
			return Choice;
		}
		default:
		{
			const FVolumeRow& Volume = VolumeRows[static_cast<std::size_t>(Row - Master)];
			return Shown(Volume.Words, OptionsText::Fill(Text::VolumeValue, {std::to_string(Settings.Volumes.*Volume.Volume)}));
		}
		}
	}

	bool Step(int32 Row, int32 Direction, FPlayerSettings& Settings, const FSoundSources& Sources)
	{
		Row = Listed(Row, Sources);
		switch (Row)
		{
		case MenuWords:
			do
			{
				StepChoice(Settings.MenuLanguage, Direction, MenuLanguageCount + 1);
			} while (!Shows(Sources, Settings.MenuLanguage));
			return true;
		case GameLanguage:
		{
			const std::vector<EDiscLanguage>& Found = Sources.Languages.Found;
			const int32 Languages = static_cast<int32>(Found.size());
			const int32 At = static_cast<int32>(std::find(Found.begin(), Found.end(), GameLanguageOf(Settings, Sources)) - Found.begin());
			Settings.GameLanguage = Found[static_cast<std::size_t>((At + Direction + Languages) % Languages)];
			return true;
		}
		case Output:
			return StepChoice(Settings.SoundOutput, Direction, 3);
		case InBackground:
			Settings.Display.bSoundInBackground = !Settings.Display.bSoundInBackground;
			return true;
		case Language:
			return !OneLanguage(Sources) && StepChoice(Settings.VoiceLanguage, Direction, 3);
		case Subtitles:
			return Sources.HasSubtitles() && StepChoice(Settings.MovieSubtitles, Direction, 3);
		case SubtitleSource:
			if (OnlySource(Sources) != EMovieSubtitleSource::Automatic)
			{
				return false;
			}
			do
			{
				StepChoice(Settings.MovieSubtitleSource, Direction, static_cast<int32>(Text::SubtitleSourceValues.size()));
			} while (!Gives(Sources, Settings.MovieSubtitleSource));
			return true;
		case Master:
		case Music:
		case Effects:
		case Voices:
		case Movies:
		{
			// A volume between the steps (the settings file's) goes to the step past it.
			int32& Volume = Settings.Volumes.*VolumeRows[static_cast<std::size_t>(Row - Master)].Volume;
			const int32 Next = Direction > 0 ? Volume / VolumeStep * VolumeStep + VolumeStep : (Volume + VolumeStep - 1) / VolumeStep * VolumeStep - VolumeStep;
			const int32 Kept = std::clamp(Next, 0, FSoundVolumes::Full);
			if (Kept == Volume)
			{
				return false;
			}
			Volume = Kept;
			return true;
		}
		default:
			return false;
		}
	}
}
