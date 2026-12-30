// Plays the game for some seconds and renders its frame to a PNG at any size, without a window, as the Unreal frontend's
// RenderScreen commandlet does, so the two frontends' pictures of a moment can be compared:
//
//   WeltallSdlRender -Games=<folder> [-Japanese] -Seconds=S -Size=WxH -Out=<file.png> [-Every=S [-From=S]] [-Setting=key=value;...]
//     [-Map=N [-FieldStory=N] [-FieldEntrance=K] [-Variables=<address>:<value>,...]] [-Pad=<buttons>,... [-PadStep=S]]
//     [-State=Full] [-Mighty] [-PartyAp=N] [-Party=a,b,c] [-Ride=a,b,c] [-GearOf=character,gear] [-Looks=character]
//     [-Menu=Mode,Parameter [-MenuAt=S]] [-Battle=Formation,Kind [-BattleAt=S] [-DeathblowsAt=S]]
//     [-Arena=a,b,c,d,e,f [-ArenaAt=S]] [-WorldMap=Place,Entrance,Yaw,Scene [-WorldMapAt=S]]
//     [-Costs] [-Textures=<folder> [-WithoutBc7]] [-Assets=<folder>] [-Saves=<folder>] [-Touch=None|x,y;x,y] [-Update=Unasked|Asking|Current|Failed|<version>]
//     [-Achievements=<folder> [-Unlock=N [-UnlockAt=S]]]
//
// The game is powered on, or with -Map a new one enters that field map. -Japanese plays the Japanese release's discs.
// -Every saves a shot every S seconds of play besides the last (the first at -From), beside it as <file>-<seconds>.png.
// -Mighty makes everyone far stronger than any battle asks for, everything learned (MakeMightyParty).
// -PartyAp gives everyone N AP a turn, 3 to 7.
// -DeathblowsAt opens the Deathblow list S seconds into play.
// -Achievements plays for the RetroAchievements account that Weltall keeps in that folder, at the service itself: what is
// unlocked is reported there. -Unlock shows the message of the N-th of the list, from 0, as if it was unlocked.
// -WithoutBc7 shows the packs as a GPU that reads no BC7 blocks does. -Costs tells what the frames from -From on took the processor to
// play and to lay out. -Setting takes lines of the settings file.
// The rest is asked for as the commandlet's options of the same names are.

#include "Achievements/Achievements.h"
#include "App/SystemWebPages.h"
#include "Foundation/PathText.h"
#include "Game/AchievementBanner.h"
#include "Game/GameSession.h"
#include "Game/GameStagedState.h"
#include "Game/GameStaging.h"
#include "Game/GameState.h"
#include "Game/SaveStore.h"
#include "Kit/Gpu/Gpu.h"
#include "Kit/Gpu/PictureFile.h"
#include "Host/GameHost.h"
#include "Host/LogReport.h"
#include "Host/PlayerControls.h"
#include "Host/PlayerTyping.h"
#include "Host/TextModFiles.h"
#include "Input/TouchPad.h"
#include "Media/GameLibrary.h"
#include "Menu/MenuGameMenus.h"
#include "Menu/MenuUpdates.h"
#include "Rendering/FrameRenderer.h"
#include "Rendering/GpuDisplayDevice.h"
#include "Sound/GameSoundSession.h"
#include "Sound/UnheardGameSound.h"
#include "Textures/TextureModLibrary.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

using namespace Weltall;
using namespace Weltall::Sdl;

namespace
{
	/** The display's frames as the commandlet takes them: a 60 Hz display. */
	constexpr double DisplaySeconds = 1.0 / 60.0;

	/** Something asked of the game a moment into play, once. */
	struct FStaged
	{
		double At = 0.0;
		std::vector<int32> Numbers;
	};

	struct FOptions
	{
		std::filesystem::path Games;
		/** The original Japanese release's discs play in place of the others. */
		bool bJapanese = false;
		std::filesystem::path Out;
		/** The texture packs shown, and the messages and font sheet; empty for none. */
		std::filesystem::path Textures;
		bool bWithoutBc7 = false;
		bool bCosts = false;
		std::filesystem::path Assets;
		/** The saves the game reads and writes; empty for none, and saving then fails. */
		std::filesystem::path Saves;
		double Seconds = 0.0;
		double Every = 0.0;
		double From = 0.0;
		int32 Width = 1920;
		int32 Height = 1080;
		FPlayerSettings Settings;
		/** The field map a new game enters, the story's progress and the entrance it is entered with; none: the game powered on. */
		std::optional<int32> Map;
		std::optional<int32> Story;
		std::optional<int32> Entrance;
		/** The saved event variables the map finds, each by its address in the scripts (hexadecimal) and with its value. */
		std::vector<std::pair<int32, uint16>> Variables;
		std::vector<FPadState> Pad;
		double PadStep = 1.0;
		/** The state that fills the menus in place of a new game's, and the party of either. */
		bool bFullState = false;
		/** Everyone's figures made far stronger than any battle asks for, everything learned. */
		bool bMightyParty = false;
		std::optional<int32> PartyAp;
		FStagedParty Party;
		std::optional<FStaged> Menu;
		std::optional<FStaged> Battle;
		double DeathblowsAt = 0.0;
		std::optional<FStaged> Arena;
		std::optional<FStaged> WorldMap;
		/** The touch controls over the picture. */
		FTouchControlsDraw Touch;
		/** What the title and the options screen know of the newest release; none: they cannot ask. */
		std::optional<FUpdateNews> Update;
		/** The RetroAchievements account the game plays for, empty for none, and which of its achievements is told as unlocked. */
		std::filesystem::path Achievements;
		std::optional<FStaged> Unlock;
	};

	/** The update check with nobody to ask. */
	class FStagedUpdates final : public IMenuUpdates
	{
	public:
		explicit FStagedUpdates(FUpdateNews InKnown) : Known(std::move(InKnown)) {}

		FUpdateNews News() override { return Known; }
		bool Check() override { return false; }
		bool OpenPage() override { return false; }

	private:
		FUpdateNews Known;
	};

	std::optional<std::string_view> OptionOf(int ArgumentCount, char** Arguments, std::string_view Name)
	{
		for (int Index = 1; Index < ArgumentCount; ++Index)
		{
			const std::string_view Argument = Arguments[Index];
			if (Argument.size() > Name.size() && Argument.starts_with(Name) && Argument[Name.size()] == '=')
			{
				return Argument.substr(Name.size() + 1);
			}
		}
		return std::nullopt;
	}

	std::vector<std::string_view> Split(std::string_view Text, char Between)
	{
		std::vector<std::string_view> Parts;
		for (std::size_t Start = 0; Start <= Text.size();)
		{
			const std::size_t End = std::min(Text.find(Between, Start), Text.size());
			Parts.push_back(Text.substr(Start, End - Start));
			Start = End + 1;
		}
		return Parts;
	}

	/** The command line, read option by option; what is malformed is told and remembered. */
	class FReader
	{
	public:
		FReader(int InCount, char** InArguments) : Count(InCount), Arguments(InArguments) {}

		std::optional<std::string_view> Text(std::string_view Name) const { return OptionOf(Count, Arguments, Name); }
		bool Has(std::string_view Name) const { return std::find(Arguments + 1, Arguments + Count, Name) != Arguments + Count; }

		double Number(std::string_view Name, double Otherwise) const
		{
			const auto Value = Text(Name);
			return Value ? std::strtod(std::string(*Value).c_str(), nullptr) : Otherwise;
		}

		std::optional<std::vector<int32>> Numbers(std::string_view Name, std::size_t Wanted)
		{
			const auto Value = Text(Name);
			if (!Value)
			{
				return std::nullopt;
			}
			std::vector<int32> Read;
			for (const std::string_view Part : Split(*Value, ','))
			{
				int32& Each = Read.emplace_back(0);
				Expect(std::from_chars(Part.data(), Part.data() + Part.size(), Each).ptr == Part.data() + Part.size(), Name);
			}
			Expect(Read.size() == Wanted, Name);
			return Read;
		}

		std::optional<int32> Number(std::string_view Name)
		{
			const auto Read = Numbers(Name, 1);
			return Read ? std::optional(Read->front()) : std::nullopt;
		}

		/** Name's numbers, asked for at Name-At. */
		std::optional<FStaged> Staged(std::string_view Name, std::size_t Wanted)
		{
			auto Read = Numbers(Name, Wanted);
			return Read ? std::optional(FStaged{Number(std::string(Name) + "At", 0.0), std::move(*Read)}) : std::nullopt;
		}

		void Expect(bool bHolds, std::string_view Name)
		{
			if (!bHolds)
			{
				std::fprintf(stderr, "%.*s cannot be read\n", static_cast<int>(Name.size()), Name.data());
				bRead = false;
			}
		}

		bool WasRead() const { return bRead; }

	private:
		int Count;
		char** Arguments;
		bool bRead = true;
	};

	/** The buttons held through each step of play, each step's joined by '+' and empty for none. */
	std::vector<FPadState> ReadPad(FReader& Reader)
	{
		static constexpr std::pair<std::string_view, EPadButton> Names[] = {{"Up", EPadButton::Up}, {"Down", EPadButton::Down}, {"Left", EPadButton::Left},
			{"Right", EPadButton::Right}, {"Cross", EPadButton::Cross}, {"Circle", EPadButton::Circle}, {"Square", EPadButton::Square},
			{"Triangle", EPadButton::Triangle}, {"L1", EPadButton::L1}, {"R1", EPadButton::R1}, {"L2", EPadButton::L2}, {"R2", EPadButton::R2},
			{"Start", EPadButton::Start}, {"Select", EPadButton::Select}};
		std::vector<FPadState> Steps;
		for (const std::string_view Step : Split(Reader.Text("-Pad").value_or(std::string_view()), ','))
		{
			FPadState& Held = Steps.emplace_back();
			for (const std::string_view Name : Split(Step, '+'))
			{
				const auto Found = std::find_if(std::begin(Names), std::end(Names), [Name](const auto& Each) { return Each.first == Name; });
				Reader.Expect(Name.empty() || Found != std::end(Names), "-Pad");
				if (Found != std::end(Names))
				{
					Held.Buttons |= FPadState::Bit(Found->second);
				}
			}
		}
		return Steps;
	}

	std::vector<std::pair<int32, uint16>> ReadVariables(FReader& Reader)
	{
		std::vector<std::pair<int32, uint16>> Read;
		const auto Text = Reader.Text("-Variables");
		for (const std::string_view Each : Text ? Split(*Text, ',') : std::vector<std::string_view>())
		{
			const auto Sides = Split(Each, ':');
			auto& [Address, Value] = Read.emplace_back();
			const auto Number = [](std::string_view Side, auto& Into, int Base) { return std::from_chars(Side.data(), Side.data() + Side.size(), Into, Base).ptr == Side.data() + Side.size(); };
			Reader.Expect(Sides.size() == 2 && Number(Sides.front(), Address, 16) && Number(Sides.back(), Value, 10), "-Variables");
		}
		return Read;
	}

	/** -Touch's controls, laid out for the picture, a finger held at each place in its width and height; None holds none. */
	FTouchControlsDraw ReadTouch(FReader& Reader, const FOptions& Options)
	{
		const auto Text = Reader.Text("-Touch");
		if (!Text)
		{
			return {};
		}
		const FControlBindings& Controls = Options.Settings.Controls;
		const float Aspect = static_cast<float>(Options.Width) / static_cast<float>(Options.Height);
		FTouchPad Pad = FTouchPad::Standard(Aspect, Controls.TouchMovement);
		uint64 Finger = 0;
		for (const std::string_view Place : *Text == "None" ? std::vector<std::string_view>() : Split(*Text, ';'))
		{
			const auto Sides = Split(Place, ',');
			Reader.Expect(Sides.size() == 2, "-Touch");
			const auto Share = [](std::string_view Side) { return std::strtof(std::string(Side).c_str(), nullptr); };
			Pad.Press(Finger++, Share(Sides.front()) * Aspect, Share(Sides.back()));
		}
		return DrawTouchPad(Pad, Options.Height, Controls.TouchOpacity);
	}

	std::optional<FUpdateNews> ReadUpdate(const FReader& Reader)
	{
		const auto Text = Reader.Text("-Update");
		if (!Text)
		{
			return std::nullopt;
		}
		for (const auto& [Name, State] : {std::pair<std::string_view, EUpdateState>{"Unasked", EUpdateState::Unasked}, {"Asking", EUpdateState::Asking},
				 {"Current", EUpdateState::Current}, {"Failed", EUpdateState::Failed}})
		{
			if (*Text == Name)
			{
				return FUpdateNews{State};
			}
		}
		return FUpdateNews{EUpdateState::Newer, std::string(*Text)};
	}

	std::optional<FOptions> ReadOptions(int ArgumentCount, char** Arguments)
	{
		FReader Reader(ArgumentCount, Arguments);
		FOptions Options;
		Options.Games = std::filesystem::path(Reader.Text("-Games").value_or(std::string_view()));
		Options.Out = std::filesystem::path(Reader.Text("-Out").value_or(std::string_view()));
		Options.Textures = std::filesystem::path(Reader.Text("-Textures").value_or(std::string_view()));
		Options.bWithoutBc7 = Reader.Has("-WithoutBc7");
		Options.bCosts = Reader.Has("-Costs");
		Options.Assets = std::filesystem::path(Reader.Text("-Assets").value_or(std::string_view()));
		Options.Saves = std::filesystem::path(Reader.Text("-Saves").value_or(std::string_view()));
		Options.bJapanese = Reader.Has("-Japanese");
		Reader.Expect(!Options.Games.empty(), "-Games");
		Reader.Expect(!Options.Out.empty(), "-Out");
		Options.Seconds = Reader.Number("-Seconds", 0.0);
		Options.Every = Reader.Number("-Every", 0.0);
		Options.From = Reader.Number("-From", Options.Every);
		if (const auto Size = Reader.Text("-Size"))
		{
			const auto Sides = Split(*Size, 'x');
			const auto Side = [&Reader](std::string_view Text, int32& Read) { Reader.Expect(std::from_chars(Text.data(), Text.data() + Text.size(), Read).ptr != Text.data(), "-Size"); };
			Side(Sides.front(), Options.Width);
			Side(Sides.back(), Options.Height);
		}
		if (const auto Lines = Reader.Text("-Setting"))
		{
			// The settings file's reader takes a key's last line.
			std::string Text = WritePlayerSettings(Options.Settings);
			for (const std::string_view Line : Split(*Lines, ';'))
			{
				Text.append(Line).push_back('\n');
			}
			Options.Settings = ReadPlayerSettings(Text);
		}
		Options.Map = Reader.Number("-Map");
		Options.Story = Reader.Number("-FieldStory");
		Options.Entrance = Reader.Number("-FieldEntrance");
		Options.Variables = ReadVariables(Reader);
		Options.Pad = ReadPad(Reader);
		Options.PadStep = Reader.Number("-PadStep", 1.0);
		Reader.Expect(Options.PadStep > 0.0, "-PadStep");
		Options.bFullState = Reader.Text("-State").has_value();
		Reader.Expect(!Options.bFullState || *Reader.Text("-State") == "Full", "-State");
		Options.bMightyParty = Reader.Has("-Mighty");
		Options.PartyAp = Reader.Number("-PartyAp");
		Reader.Expect(!Options.PartyAp || (*Options.PartyAp >= 3 && *Options.PartyAp <= 7), "-PartyAp");
		if (const auto Members = Reader.Numbers("-Party", 3))
		{
			Options.Party.Members.emplace();
			std::transform(Members->begin(), Members->end(), Options.Party.Members->begin(), [](int32 Member) { return static_cast<uint8>(Member); });
		}
		if (const auto Ride = Reader.Numbers("-Ride", 3))
		{
			std::transform(Ride->begin(), Ride->end(), std::back_inserter(Options.Party.Ride), [](int32 Rides) { return static_cast<uint8>(Rides); });
		}
		if (const auto GearOf = Reader.Numbers("-GearOf", 2))
		{
			Options.Party.Gears.emplace_back(static_cast<uint8>(GearOf->front()), static_cast<uint8>(GearOf->back()));
		}
		if (const auto Other = Reader.Number("-Looks"))
		{
			Options.Party.Looks.push_back(static_cast<uint8>(*Other));
		}
		Options.Menu = Reader.Staged("-Menu", 2);
		Options.Battle = Reader.Staged("-Battle", 2);
		Options.DeathblowsAt = Reader.Number("-DeathblowsAt", 0.0);
		Options.Arena = Reader.Staged("-Arena", 6);
		Options.WorldMap = Reader.Staged("-WorldMap", 4);
		Options.Touch = ReadTouch(Reader, Options);
		Options.Update = ReadUpdate(Reader);
		Options.Achievements = std::filesystem::path(Reader.Text("-Achievements").value_or(std::string_view()));
		Options.Unlock = Reader.Staged("-Unlock", 1);
		Reader.Expect(!Options.Unlock || !Options.Achievements.empty(), "-Unlock");
		return Reader.WasRead() ? std::optional(std::move(Options)) : std::nullopt;
	}

	/** Asks the game for what is staged Elapsed seconds into play, each once a field takes it. */
	void Stage(FGameRun& Run, FAchievements* Achievements, FOptions& Options, double Elapsed)
	{
		FGameLoop* Loop = Run.Loop();
		if (Loop == nullptr || Run.Session() == nullptr)
		{
			return;
		}
		FGameState& State = Run.Session()->Game();
		const auto Ask = [Elapsed](std::optional<FStaged>& Staged, auto&& Request)
		{
			if (Staged && Elapsed >= Staged->At && Request(Staged->Numbers))
			{
				Staged.reset();
			}
		};
		Ask(Options.Menu, [&](const std::vector<int32>& Numbers)
		{
			Options.Party.Apply(State);
			return RequestMenu(Loop, static_cast<uint8>(Numbers[0]), static_cast<uint8>(Numbers[1]));
		});
		Ask(Options.Battle, [&](const std::vector<int32>& Numbers)
		{
			Options.Party.Apply(State, Loop);
			return RequestBattle(Loop, static_cast<uint8>(Numbers[0]), static_cast<uint8>(Numbers[1]));
		});
		Ask(Options.WorldMap, [&](const std::vector<int32>& Numbers)
		{
			Options.Party.Apply(State, Loop);
			const auto Word = [&Numbers](std::size_t At) { return static_cast<uint16>(Numbers[At]); };
			return RequestWorldMap(Loop, State, Word(0), Word(1), Word(2), Word(3));
		});
		Ask(Options.Arena, [Loop](const std::vector<int32>& Numbers)
		{
			std::array<uint8, 6> Match{};
			std::transform(Numbers.begin(), Numbers.end(), Match.begin(), [](int32 Number) { return static_cast<uint8>(Number); });
			return RequestArena(Loop, Match);
		});
		Ask(Options.Unlock, [&Run, Achievements](const std::vector<int32>& Numbers)
		{
			const std::vector<FAchievement> List = Achievements->List();
			const std::size_t Wanted = static_cast<std::size_t>(Numbers[0]);
			if (Wanted >= List.size())
			{
				return false;
			}
			Run.UnlockBanner().Show(List[Wanted].Title, List[Wanted].Points, List[Wanted].Badge);
			return true;
		});
	}

	/** Draws a frame into a picture of the options' size and saves it as a PNG; false when it cannot (logged). */
	bool SaveFrame(SDL_GPUDevice* Device, FFrameRenderer& Renderer, const FOptions& Options, const FDisplayFrame& Frame, const std::filesystem::path& Path)
	{
		const auto Draw = [&](SDL_GPUCommandBuffer* Commands, SDL_GPUTexture* Target)
		{
			Renderer.Render(Commands, Target, Options.Width, Options.Height, Options.Settings.Display, Frame, Options.Touch);
		};
		const bool bSaved = SdlKit::SavePicture(Device, Options.Width, Options.Height, Draw, PathText(Path).c_str());
		if (!bSaved)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s cannot be saved: %s", PathText(Path).c_str(), SDL_GetError());
		}
		return bSaved;
	}

	/** The game's frame with every replacement picture it shows: they are read in the background, and arrive at a later frame than the first that asks. */
	FDisplayFrame CaptureWhole(FGameHost& Host, FTextureModLibrary& Packs)
	{
		constexpr int32 MostTries = 40;
		// Longer than a field's scenery waits between two makings while its pictures arrive.
		constexpr Uint32 TryMilliseconds = 300;
		FDisplayFrame Frame = Host.Capture();
		uint64 Asked = 0;
		for (int32 Try = 0; Packs.IsReplacing() && Asked != Packs.DecodesStarted() && Try < MostTries; ++Try)
		{
			Asked = Packs.DecodesStarted();
			Packs.FinishDecodes();
			SDL_Delay(TryMilliseconds);
			Frame = Host.Capture();
		}
		return Frame;
	}

	/** What one part of each frame took. */
	class FCosts
	{
	public:
		template <typename TPart>
		void Take(const TPart& Part)
		{
			const Uint64 Start = SDL_GetTicksNS();
			Part();
			Milliseconds.push_back(static_cast<double>(SDL_GetTicksNS() - Start) / SDL_NS_PER_MS);
		}

		void Tell(const char* Name)
		{
			if (Milliseconds.empty())
			{
				return;
			}
			std::sort(Milliseconds.begin(), Milliseconds.end());
			const auto At = [this](double Part) { return Milliseconds[static_cast<std::size_t>(Part * static_cast<double>(Milliseconds.size() - 1))]; };
			const double Mean = std::accumulate(Milliseconds.begin(), Milliseconds.end(), 0.0) / static_cast<double>(Milliseconds.size());
			std::printf("%s: mean %.3f, median %.3f, 99%% %.3f, worst %.3f ms over %d frames\n", Name, Mean, At(0.5), At(0.99), Milliseconds.back(),
				static_cast<int>(Milliseconds.size()));
		}

	private:
		std::vector<double> Milliseconds;
	};

	std::filesystem::path ShotPath(const std::filesystem::path& Out, double Seconds)
	{
		char Name[32];
		std::snprintf(Name, sizeof(Name), "-%06.2f.png", Seconds);
		std::filesystem::path Path = Out;
		return Path.replace_filename(Out.stem().string() + Name);
	}
}

namespace
{
	/** Plays the game the options' seconds and saves its shots; the process's exit code. */
	int Render(SDL_GPUDevice* Device, FOptions Options)
	{
		const std::unique_ptr<FFrameRenderer> Renderer = FFrameRenderer::Create(Device, SdlKit::PictureFormat);
		if (!Renderer)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game cannot be drawn: %s", SDL_GetError());
			return 1;
		}
		FGameLibrary Library = FGameLibrary::Scan(Options.Games);
		Library.SetLanguage(Options.bJapanese ? EDiscLanguage::Japanese : Options.Settings.GameLanguage);
		const FIso9660* Disc = Library.PlayableDisc(1) != nullptr ? Library.PlayableDisc(1) : Library.PlayableDisc(2);
		if (Disc == nullptr)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No disc of the game in %s", PathText(Options.Games).c_str());
			return 1;
		}
		if (!Options.Assets.empty())
		{
			if (const std::optional<FError> Error = GiveTextMods(Library, Options.Assets, LogReport))
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "%s", Error->Message.c_str());
				return 1;
			}
		}
		// The sound goes after the game that plays it, and what the display keeps after the game: declared first, they are let go last.
		FTextureModLibrary Packs(LogReport, Options.bWithoutBc7 ? SurfaceAtlasFor(SdlKit::MostTextureSize, false) : FGpuDisplayDevice::SurfaceAtlas(Device));
		if (!Options.Textures.empty())
		{
			Packs.Configure({Options.Textures, true, false});
		}
		FGpuDisplayDevice DisplayDevice(Device, Packs);
		std::unique_ptr<FGameSoundSession> Sound;
		std::unique_ptr<FUnheardGameSound> Unheard;
		const auto StartSound = [&]() -> FGameSoundSession*
		{
			Unheard.reset();
			Sound.reset();
			auto Started = FGameSoundSession::Start(*Disc);
			if (!Started)
			{
				return nullptr;
			}
			Sound = std::move(*Started);
			Unheard = std::make_unique<FUnheardGameSound>(*Sound->Sound());
			return Sound.get();
		};
		const char* Base = SDL_GetBasePath();
		const FContentFolder Content(TextPath(Base != nullptr ? Base : ""));
		const FGameHost::FFiles Files{Content, {}};
		FSystemWebPages Web;
		std::unique_ptr<FAchievements> Achievements;
		FPlayerTyping Typing;
		if (!Options.Achievements.empty())
		{
			Achievements = std::make_unique<FAchievements>(Web, WELTALL_VERSION, Options.Achievements, LogReport);
		}
		const FIso9660* OtherDisc = Library.PlayableDisc(1) != nullptr ? Library.PlayableDisc(2) : nullptr;
		auto Started = !Options.Map ? FGameHost::PowerOn(*Disc, OtherDisc, Files, StartSound, Options.Settings, DisplayDevice)
			: FGameHost::EnterField(*Disc, OtherDisc, Files, StartSound, Options.Settings, DisplayDevice, static_cast<uint16>(*Options.Map), [&Options](FGameSession& Session)
		{
			FGameState& State = Session.Game();
			if (Options.Story)
			{
				State.SetSavedEventVariable(0, static_cast<uint16>(*Options.Story));
				// As a game loaded there goes on: without the card of the chapter it is already in.
				Session.ChapterCard().Know(Session.Chapter(), Session.Subtitle());
			}
			if (Options.Entrance)
			{
				State.SetSavedEventVariable(1, static_cast<uint16>(*Options.Entrance));
				State.SetFieldEntrance(static_cast<uint16>(*Options.Entrance));
			}
			for (const auto& [Address, Value] : Options.Variables)
			{
				State.SetSavedEventVariable(Address / 2, Value);
			}
			// A field takes its characters as it is entered.
			Options.Party.Apply(State);
		});
		if (!Started)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "The game cannot start: %s", Started.Error().Message.c_str());
			return 1;
		}
		std::optional<FSaveStore> Saves;
		if (!Options.Saves.empty())
		{
			Saves.emplace(Options.Saves);
		}
		FGameHost& Host = **Started;
		Host.Run().SetSaves(Saves ? &*Saves : nullptr);
		if (FGameSession* Session = Host.Run().Session())
		{
			if (Options.bFullState)
			{
				MakeFullState(Session->Game());
			}
			if (Options.bMightyParty)
			{
				MakeMightyParty(Session->Game());
			}
			if (Options.PartyAp)
			{
				SetTurnAp(Session->Game(), static_cast<uint8>(*Options.PartyAp));
			}
			Options.Party.Apply(Session->Game());
		}
		Host.Run().SetLanguages({Library.Languages(), Library.PlayedLanguage(), EDiscLanguage::Automatic});
		// The options screen, as the game has it, its display settings those the next shots are drawn with.
		Host.Run().Menus().SetSettingsKept([&Host](const FPlayerSettings& Kept) { Host.Run().ApplySettings(Kept); });
		Host.Run().Menus().SetSettingsFollowed([&Options](const FPlayerSettings& Changed) { Options.Settings.Display = Changed.Display; });
		FStagedUpdates Updates(Options.Update.value_or(FUpdateNews{}));
		Host.Run().Menus().SetUpdates(Options.Update ? &Updates : nullptr);
		Host.Run().SetAchievements(Achievements.get());
		Host.Run().Menus().SetAchievements(Achievements.get(), &Typing);
		FPlayerControls Controls(Options.Settings.Controls.ForGame(Host.Run().Identity().bJapaneseCommands));
		Host.Run().Menus().SetKeys(&Controls);
		Host.Run().Menus().SetQuit([]() { SDL_Log("The title's Exit closes the game."); });
		double NextShot = Options.From;
		FCosts Playing;
		FCosts LayingOut;
		for (double Elapsed = 0.0; Elapsed + DisplaySeconds / 2 < Options.Seconds; Elapsed += DisplaySeconds)
		{
			Stage(Host.Run(), Achievements.get(), Options, Elapsed);
			if (Options.DeathblowsAt > 0.0 && Elapsed < Options.DeathblowsAt && Elapsed + DisplaySeconds >= Options.DeathblowsAt)
			{
				Host.Run().PressPortKey(EControlAction::DeathblowList);
			}
			const std::size_t Step = static_cast<std::size_t>(Elapsed / Options.PadStep);
			const auto Play = [&]() { Host.Run().Update(DisplaySeconds, Step < Options.Pad.size() ? Options.Pad[Step] : FPadState{}); };
			// As a display takes a frame every tick: some of what is shown is made of the frame shown before it.
			FDisplayFrame Shown;
			const auto LayOut = [&]() { Shown = Host.Capture(); };
			if (Options.bCosts && Elapsed >= Options.From)
			{
				Playing.Take(Play);
				LayingOut.Take(LayOut);
			}
			else
			{
				Play();
				LayOut();
			}
			Unheard->Advance(DisplaySeconds);
			if (Options.Every > 0.0 && Elapsed + DisplaySeconds >= NextShot)
			{
				if (!SaveFrame(Device, *Renderer, Options, Packs.IsReplacing() ? CaptureWhole(Host, Packs) : Shown, ShotPath(Options.Out, NextShot)))
				{
					return 1;
				}
				NextShot += Options.Every;
			}
		}
		Playing.Tell("playing");
		LayingOut.Tell("laying out");
		return SaveFrame(Device, *Renderer, Options, CaptureWhole(Host, Packs), Options.Out) ? 0 : 1;
	}
}

int main(int ArgumentCount, char** Arguments)
{
	const std::optional<FOptions> Options = ReadOptions(ArgumentCount, Arguments);
	if (!Options)
	{
		std::fprintf(stderr, "WeltallSdlRender -Games=<folder> -Seconds=S -Size=WxH -Out=<file.png>; the rest at the top of RenderScreen.cpp\n");
		return 2;
	}
	// The offscreen driver opens no window: nothing appears on the desktop.
	SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL cannot start: %s", SDL_GetError());
		return 1;
	}
	int Result = 1;
	if (SDL_GPUDevice* Device = SdlKit::CreateGpuDevice())
	{
		SDL_Log("Drawing through %s", SDL_GetGPUDeviceDriver(Device));
		Result = Render(Device, *Options);
		SDL_DestroyGPUDevice(Device);
	}
	else
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No GPU device: %s", SDL_GetError());
	}
	SDL_Quit();
	return Result;
}
