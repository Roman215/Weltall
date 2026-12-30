#include "RenderStaging.h"

#include "Game/GameSession.h"
#include "Game/GameStaging.h"
#include "Game/GameState.h"
#include "Game/GearPartTables.h"
#include "Game/OriginalSave.h"
#include "Game/SaveLoad.h"
#include "Field/EventPlacement.h"
#include "Field/FieldFollowers.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "HAL/FileManager.h"
#include "Menu/MenuGameMenus.h"
#include "Menu/MenuSaveCards.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Screens/GameLoopScreen.h"

#include <filesystem>
#include <vector>
#include <span>
#include <utility>

DEFINE_LOG_CATEGORY_STATIC(LogRenderStaging, Log, All);

namespace
{
	/** What -State=Strong gives everyone a turn. */
	constexpr uint8 StrongPartyAp = 6;

	/** The state the game plays, changed before its next frame; null where it could not start again. */
	Weltall::FGameState* StateOf(FGameLoopScreen& Screen)
	{
		Weltall::FGameSession* Session = Screen.Run().Session();
		return Session != nullptr ? &Session->Game() : nullptr;
	}

	/** Stands the field's leader at (X, Z) of a walkmesh layer, its followers with it and the view snapping to it (logged where there is no ground). */
	bool StandLeader(Weltall::FEventContext& Context, int32 X, int32 Z, int32 Layer)
	{
		// The leader first, then each follower on the same point: the trail they follow starts afresh there.
		std::vector<uint8> Placed{Context.LeaderActor};
		for (const uint8 Member : Context.PartyActors)
		{
			Weltall::FEventActorState* Follower = Member != Context.LeaderActor ? Context.StateOf(Member) : nullptr;
			if (Follower != nullptr && (Follower->Flags0 & Weltall::EventActorFlags0::PartyFollower) != 0)
			{
				Placed.push_back(Member);
			}
		}
		for (const uint8 Actor : Placed)
		{
			Weltall::FEventActorState* State = Context.StateOf(Actor);
			if (State == nullptr || Actor >= Context.Actors.size())
			{
				continue;
			}
			Weltall::FEventActorState Moved = *State;
			Weltall::FFieldActor Record = Context.Actors[Actor];
			Moved.Layer = static_cast<uint16>(Layer);
			if (!Weltall::PlaceActor(Moved, Record, *Context.Walkmesh, X, Z))
			{
				UE_LOG(LogRenderStaging, Error, TEXT("-LeaderAt: layer %d holds no ground at (%d, %d)"), Layer, X, Z);
				return true;
			}
			*State = Moved;
			Context.Actors[Actor] = Record;
			if (Weltall::FSprite* Sprite = Context.Models != nullptr ? Context.Models->ActorSprite(Actor) : nullptr)
			{
				Sprite->FloorY = State->FloorHeight;
				Sprite->Position = State->Position;
				Sprite->Velocity = {};
			}
		}
		Weltall::RestartFollowTrail(Context);
		Context.Camera.SnapTicks = 2;
		UE_LOG(LogRenderStaging, Display, TEXT("Stood the leader at (%d, %d) on layer %d"), X, Z, Layer);
		return true;
	}
}

bool FRenderStaging::Parse(const FString& Params, FRenderStaging& Staging)
{
	FString State;
	if (FParse::Value(*Params, TEXT("State="), State))
	{
		if (State != TEXT("Full") && State != TEXT("Weak") && State != TEXT("Strong") && State != TEXT("Rising"))
		{
			UE_LOG(LogRenderStaging, Error, TEXT("Unknown -State=%s (Full, Weak, Strong, Rising)"), *State);
			return false;
		}
		Staging.bFullState = true;
		Staging.bWeakParty = State == TEXT("Weak");
		Staging.bRisingParty = State == TEXT("Rising");
		Staging.bStrongParty = Staging.bRisingParty || State == TEXT("Strong");
	}
	Staging.bMightyParty = FParse::Param(*Params, TEXT("Mighty"));
	FParse::Value(*Params, TEXT("PartyAp="), Staging.PartyAp);
	if (Staging.PartyAp < 0 || Staging.PartyAp > 7)
	{
		UE_LOG(LogRenderStaging, Error, TEXT("-PartyAp takes 3 to 7"));
		return false;
	}
	// The world map's own screen takes -Party for the party it starts with, and -Looks. Its dash keeps a setting's key ending in "party"
	// (-Setting=...rebalanced_party=true) from reading as the option.
	FString Screen;
	FParse::Value(*Params, TEXT("Screen="), Screen);
	FString Party;
	FString Cards;
	const bool bSavedState = FParse::Value(*Params, TEXT("FieldCards="), Cards);
	if (Screen != TEXT("WorldMap") && FParse::Value(*Params, TEXT("-Party="), Party, false))
	{
		TArray<FString> Parts;
		Party.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != 3 || !(Staging.bFullState || bSavedState))
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-Party takes a,b,c and a -State or a save (-FieldCards)"));
			return false;
		}
		Staging.Party.Members.emplace();
		for (int32 Slot = 0; Slot < 3; ++Slot)
		{
			(*Staging.Party.Members)[static_cast<std::size_t>(Slot)] = static_cast<uint8>(FCString::Atoi(*Parts[Slot]));
		}
	}
	FString Ride;
	if (FParse::Value(*Params, TEXT("Ride="), Ride, false))
	{
		TArray<FString> Parts;
		Ride.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != 3)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-Ride takes a,b,c"));
			return false;
		}
		for (const FString& Part : Parts)
		{
			Staging.Party.Ride.push_back(static_cast<uint8>(FCString::Atoi(*Part)));
		}
	}
	FString GearOf;
	if (FParse::Value(*Params, TEXT("GearOf="), GearOf, false))
	{
		TArray<FString> Pairs;
		GearOf.ParseIntoArray(Pairs, TEXT(","));
		for (const FString& Pair : Pairs)
		{
			TArray<FString> Parts;
			Pair.ParseIntoArray(Parts, TEXT(":"));
			if (Parts.Num() != 2)
			{
				UE_LOG(LogRenderStaging, Error, TEXT("-GearOf takes character:gear, or several with commas between"));
				return false;
			}
			Staging.Party.Gears.emplace_back(static_cast<uint8>(FCString::Atoi(*Parts[0])), static_cast<uint8>(FCString::Atoi(*Parts[1])));
		}
	}
	FString Looks;
	if (Screen != TEXT("WorldMap") && FParse::Value(*Params, TEXT("Looks="), Looks, false))
	{
		TArray<FString> Parts;
		Looks.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			Staging.Party.Looks.push_back(static_cast<uint8>(FCString::Atoi(*Part)));
		}
	}
	FString Order;
	if (FParse::Value(*Params, TEXT("Order="), Order, false))
	{
		TArray<FString> Parts;
		Order.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			Staging.Order.Add(FCString::Atoi(*Part));
		}
	}
	FString Card;
	if (FParse::Value(*Params, TEXT("Card="), Card, false))
	{
		FString Chapter;
		FString Subtitle;
		if (Card.Split(TEXT(","), &Chapter, &Subtitle))
		{
			Staging.CardChapter = FCString::Atoi(*Chapter);
			Staging.CardSubtitle = FCString::Atoi(*Subtitle);
		}
		else
		{
			Staging.CardChapter = FCString::Atoi(*Card);
		}
	}
	FParse::Value(*Params, TEXT("CardAt="), Staging.CardAt);
	FString Area;
	if (FParse::Value(*Params, TEXT("MenuArea="), Area))
	{
		if (Area != TEXT("Screen") && Area != TEXT("Wide"))
		{
			UE_LOG(LogRenderStaging, Error, TEXT("Unknown -MenuArea=%s (Screen, Wide)"), *Area);
			return false;
		}
		Staging.bWideMenuArea = Area == TEXT("Wide");
	}
	// With its dash: the setting controls.original_button_icons would match the bare name.
	FString Icons;
	if (FParse::Value(*Params, TEXT("-Icons="), Icons))
	{
		static const TCHAR* const Sets[] = {TEXT("Keyboard"), TEXT("Xbox"), TEXT("PlayStation"), TEXT("Nintendo"), TEXT("SteamDeck")};
		const int32 Found = TArrayView<const TCHAR* const>(Sets).IndexOfByPredicate([&Icons](const TCHAR* Name) { return Icons == Name; });
		if (Found == INDEX_NONE)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("Unknown -Icons=%s (Keyboard, Xbox, PlayStation, Nintendo, SteamDeck)"), *Icons);
			return false;
		}
		Staging.bIcons = true;
		Staging.Glyphs.Set = static_cast<Weltall::EButtonIconSet>(Found);
	}
	FString Keys;
	if (FParse::Value(*Params, TEXT("Keys="), Keys, false))
	{
		TArray<FString> Parts;
		Keys.ParseIntoArray(Parts, TEXT(","));
		for (const FString& Part : Parts)
		{
			const bool bAxis = Part.EndsWith(TEXT("+")) || Part.EndsWith(TEXT("-"));
			const FString Name = bAxis ? Part.LeftChop(1) : Part;
			Staging.Keys.Keys.Add({TCHAR_TO_UTF8(*Name), bAxis ? (Part.EndsWith(TEXT("+")) ? 1 : -1) : 0});
		}
		Staging.bKeys = true;
	}
	Staging.bMenuAssets = FParse::Param(*Params, TEXT("MenuAssets"));
	FString Saves;
	if (FParse::Value(*Params, TEXT("Saves="), Saves, false))
	{
		Staging.Saves.emplace(std::filesystem::path(*FPaths::ConvertRelativePathToFull(Saves)));
	}
	FString States;
	if (FParse::Value(*Params, TEXT("States="), States, false))
	{
		Staging.States.emplace(std::filesystem::path(*FPaths::ConvertRelativePathToFull(States)));
	}
	FString StateKeys;
	if (FParse::Value(*Params, TEXT("StateKeys="), StateKeys, false))
	{
		TArray<FString> Presses;
		StateKeys.ParseIntoArray(Presses, TEXT(","));
		for (const FString& Press : Presses)
		{
			FString At;
			FString Key;
			const TMap<FString, Weltall::EControlAction> Named{{TEXT("Save"), Weltall::EControlAction::SaveState},
				{TEXT("Load"), Weltall::EControlAction::LoadState}, {TEXT("Next"), Weltall::EControlAction::NextStateSlot},
				{TEXT("Previous"), Weltall::EControlAction::PreviousStateSlot}, {TEXT("Log"), Weltall::EControlAction::MessageLog},
				{TEXT("Deathblows"), Weltall::EControlAction::DeathblowList}, {TEXT("Faster"), Weltall::EControlAction::SpeedUp},
				{TEXT("Slower"), Weltall::EControlAction::SlowDown}};
			if (!Press.Split(TEXT(":"), &At, &Key) || !At.IsNumeric() || !Named.Contains(Key))
			{
				UE_LOG(LogRenderStaging, Error, TEXT("-StateKeys takes S:Key, each after a ',', Key Save, Load, Next, Previous, Log, Deathblows, Faster or Slower: '%s'"), *Press);
				return false;
			}
			Staging.StateKeys.Add({FCString::Atod(*At), Named[Key]});
		}
	}
	FString Menu;
	if (FParse::Value(*Params, TEXT("Menu="), Menu, false))
	{
		TArray<FString> Parts;
		Menu.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() < 1 || Parts.Num() > 2)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-Menu takes Mode or Mode,Parameter"));
			return false;
		}
		Staging.MenuMode = FCString::Atoi(*Parts[0]);
		Staging.MenuParameter = Parts.Num() > 1 ? FCString::Atoi(*Parts[1]) : 0;
		FParse::Value(*Params, TEXT("MenuAt="), Staging.MenuAt);
	}
	FString Battle;
	if (FParse::Value(*Params, TEXT("Battle="), Battle, false))
	{
		TArray<FString> Parts;
		Battle.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() < 1 || Parts.Num() > 2)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-Battle takes Formation or Formation,Kind"));
			return false;
		}
		Staging.BattleFormation = FCString::Atoi(*Parts[0]);
		Staging.BattleKind = Parts.Num() > 1 ? FCString::Atoi(*Parts[1]) : 0;
		FParse::Value(*Params, TEXT("BattleAt="), Staging.BattleAt);
		FParse::Value(*Params, TEXT("BattleEvery="), Staging.BattleEvery);
	}
	FString LeaderAt;
	if (FParse::Value(*Params, TEXT("LeaderAt="), LeaderAt, false))
	{
		TArray<FString> Parts;
		LeaderAt.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != 3)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-LeaderAt takes X,Z,Layer"));
			return false;
		}
		for (const FString& Part : Parts)
		{
			Staging.LeaderAt.Add(FCString::Atoi(*Part));
		}
		FParse::Value(*Params, TEXT("LeaderAtTime="), Staging.LeaderAtTime);
	}
	// With its dash: the setting mods.perfect_works.arena would match the bare name.
	FString Arena;
	if (FParse::Value(*Params, TEXT("-Arena="), Arena, false))
	{
		TArray<FString> Parts;
		Arena.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != 6)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-Arena takes the match's six bytes: From,Kind,Gear1,Gear2,Wins,Level"));
			return false;
		}
		std::array<uint8, 6> Match{};
		for (int32 Byte = 0; Byte < 6; ++Byte)
		{
			Match[static_cast<std::size_t>(Byte)] = static_cast<uint8>(FCString::Atoi(*Parts[Byte]));
		}
		Staging.Arena = Match;
		FParse::Value(*Params, TEXT("-ArenaAt="), Staging.ArenaAt);
	}
	FString WorldMap;
	if (FParse::Value(*Params, TEXT("-WorldMap="), WorldMap, false))
	{
		TArray<FString> Parts;
		WorldMap.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() != 4)
		{
			UE_LOG(LogRenderStaging, Error, TEXT("-WorldMap takes Place,Entrance,Yaw,Scene"));
			return false;
		}
		Staging.WorldMap.emplace();
		for (int32 Word = 0; Word < 4; ++Word)
		{
			(*Staging.WorldMap)[static_cast<std::size_t>(Word)] = static_cast<uint16>(FCString::Atoi(*Parts[Word]));
		}
		FParse::Value(*Params, TEXT("-WorldMapAt="), Staging.WorldMapAt);
	}
	return true;
}

void FRenderStaging::Begin(FGameLoopScreen& Screen)
{
	Screen.SetMenuDrawingAreaWide(bWideMenuArea);
	if (Saves)
	{
		Screen.Run().SetSaves(&*Saves);
	}
	if (States)
	{
		Screen.Run().SetSaveStates(&*States);
	}
	if (bIcons)
	{
		Screen.Run().SetButtonGlyphs(&Glyphs);
	}
	if (bKeys)
	{
		Keys.Set = Glyphs.Set;
		Screen.Run().Menus().SetKeys(&Keys);
	}
	if (bMenuAssets)
	{
		Screen.Run().Menus().SetAssets(&Assets);
	}
	Weltall::FGameState* State = StateOf(Screen);
	if (State == nullptr)
	{
		return;
	}
	if (bFullState)
	{
		Weltall::MakeFullState(*State);
	}
	Party.Apply(*State);
	if (bWeakParty)
	{
		Weltall::SetNearDeath(*State);
	}
	if (bStrongParty)
	{
		Weltall::SetTurnAp(*State, StrongPartyAp);
	}
	if (bRisingParty)
	{
		Weltall::SetNearNextLevel(*State);
	}
	if (bMightyParty)
	{
		Weltall::MakeMightyParty(*State);
	}
	if (PartyAp != 0)
	{
		Weltall::SetTurnAp(*State, static_cast<uint8>(PartyAp));
	}
	if (!Order.IsEmpty())
	{
		std::vector<uint8> Shown;
		for (const int32 Character : Order)
		{
			Shown.push_back(static_cast<uint8>(Character));
		}
		Weltall::FPartyOrder Arranged;
		Arranged.Arrange(State->Party(), Shown);
		State->SetPartyOrder(Arranged);
	}
}

std::optional<Weltall::FPressedKey> FRenderKeys::TakePressed()
{
	constexpr double Delay = 1.0;
	if (!bListening || !ListenedAt || Now < *ListenedAt + Delay || !Keys.IsValidIndex(Next))
	{
		return std::nullopt;
	}
	return Keys[Next++];
}

void FRenderKeys::Advance(double Elapsed)
{
	Now = Elapsed;
	if (bListening && !ListenedAt)
	{
		ListenedAt = Elapsed;
	}
}

void FRenderStaging::Advance(FGameLoopScreen& Screen, double Elapsed)
{
	Keys.Advance(Elapsed);
	if (MenuMode >= 0 && !bMenuAsked && Elapsed >= MenuAt)
	{
		if (Weltall::FGameState* State = StateOf(Screen))
		{
			Party.Apply(*State);
		}
		bMenuAsked = Weltall::RequestMenu(Screen.Run().Loop(), static_cast<uint8>(MenuMode), static_cast<uint8>(MenuParameter));
	}
	if (BattleFormation >= 0 && (!bBattleAsked || BattleEvery > 0.0) && Elapsed >= BattleAt)
	{
		if (Weltall::FGameState* State = StateOf(Screen))
		{
			Party.Apply(*State, Screen.Run().Loop());
			// A map's entry may have healed the party: a point from death again as the battle starts.
			if (bWeakParty)
			{
				Weltall::SetNearDeath(*State);
			}
		}
		if (Weltall::RequestBattle(Screen.Run().Loop(), static_cast<uint8>(BattleFormation), static_cast<uint8>(BattleKind)))
		{
			bBattleAsked = true;
			BattleAt = Elapsed + BattleEvery;
		}
	}
	if (!LeaderAt.IsEmpty() && !bLeaderPlaced && Elapsed >= LeaderAtTime)
	{
		Weltall::FGameLoop* Loop = Screen.Run().Loop();
		if (Weltall::FFieldProgram* Field = Loop != nullptr ? Loop->Field() : nullptr)
		{
			bLeaderPlaced = StandLeader(Field->Runtime().Context(), LeaderAt[0], LeaderAt[1], LeaderAt[2]);
		}
	}
	if (Arena && !bArenaAsked && Elapsed >= ArenaAt)
	{
		bArenaAsked = Weltall::RequestArena(Screen.Run().Loop(), *Arena);
	}
	if (WorldMap && !bWorldMapAsked && Elapsed >= WorldMapAt)
	{
		if (Weltall::FGameState* State = StateOf(Screen))
		{
			Party.Apply(*State, Screen.Run().Loop());
			const auto& [Place, Entrance, Yaw, Scene] = *WorldMap;
			bWorldMapAsked = Weltall::RequestWorldMap(Screen.Run().Loop(), *State, Place, Entrance, Yaw, Scene);
		}
	}
	if (CardChapter > 0 && !bCardShown && Elapsed >= CardAt)
	{
		if (Weltall::FGameSession* Session = Screen.Run().Session())
		{
			Weltall::ShowChapterCard(*Session, CardChapter, CardSubtitle);
			bCardShown = true;
		}
	}
	for (FStateKey& Key : StateKeys)
	{
		if (!Key.bPressed && Elapsed >= Key.At)
		{
			Screen.PressPortKey(Key.Action);
			Key.bPressed = true;
		}
	}
}

bool LoadSaveOfStory(Weltall::FGameSession& Session, const FString& Folder, int32 Story)
{
	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *Folder, TEXT("*"), true, false);
	Files.Sort();
	std::optional<Weltall::FOriginalSave> Chosen;
	for (const FString& File : Files)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *File))
		{
			continue;
		}
		const std::span<const uint8> Data(Bytes.GetData(), static_cast<std::size_t>(Bytes.Num()));
		auto Saves = Weltall::ReadCardImageSaves(Data);
		if (!Saves)
		{
			// Or one of the port's own save files, a save's data alone.
			auto Own = Weltall::FOriginalSave::FromData(Data);
			if (!Own)
			{
				continue;
			}
			Saves = std::vector<Weltall::FOriginalSave>{std::move(*Own)};
		}
		for (Weltall::FOriginalSave& Save : *Saves)
		{
			if (Save.StoryProgress() <= Story && (!Chosen || Save.StoryProgress() > Chosen->StoryProgress()))
			{
				Chosen.emplace(std::move(Save));
			}
		}
	}
	if (!Chosen)
	{
		UE_LOG(LogRenderStaging, Error, TEXT("No save of the folder was made with the story at %d or before"), Story);
		return false;
	}
	auto Tables = Weltall::FGearPartTables::Load(Session.Image(), Session.Index());
	if (!Tables)
	{
		UE_LOG(LogRenderStaging, Error, TEXT("The gear parts cannot be read: %hs"), Tables.Error().Message.c_str());
		return false;
	}
	Tables->SetRebalancedRules(Session.Balance().BattleRules == Weltall::EBattleRules::Rebalanced);
	auto Loaded = Weltall::LoadOriginalSave(*Chosen, Session.Game(), *Tables, Session.Text().NameTables);
	if (!Loaded)
	{
		UE_LOG(LogRenderStaging, Error, TEXT("The save cannot be loaded: %hs"), Loaded.Error().Message.c_str());
		return false;
	}
	UE_LOG(LogRenderStaging, Display, TEXT("Loaded the save made with the story at %d"), Chosen->StoryProgress());
	Session.Game() = std::move(*Loaded);
	return true;
}
