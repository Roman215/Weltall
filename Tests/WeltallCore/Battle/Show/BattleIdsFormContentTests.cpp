
#include "Battle/BattleRuntime.h"
#include "Battle/Show/BattlePresentation.h"
#include "Foundation/LittleEndian.h"
#include "Formats/Tim.h"
#include "Game/BattleGameProgram.h"
#include "Game/CharacterLooks.h"
#include "Game/FieldProgram.h"
#include "Game/GameLoop.h"
#include "Game/GameState.h"
#include "Game/IdsPictures.h"
#include "Support/GameDiscs.h"
#include "Support/PlayedGame.h"
#include "Timing/PsxTiming.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;

// Fei's change into Id in a battle played through the whole game loop with the real show: his sprite, his portrait and
// his gear changed and changed back, his turns counted, the battle going on.
namespace
{
	constexpr std::size_t FeisRecord = 0x26C;
	constexpr std::size_t GearRecords = 0x978;
	constexpr std::size_t GearSize = 0xA4;
	constexpr std::size_t FeisSkills = 0x16C0;
	constexpr std::size_t CharacterHp = 0x4C;
	constexpr std::size_t CharacterEp = 0x50;
	constexpr std::size_t CharacterAgility = 0x5A;
	constexpr std::size_t GearFuel = 0x38;
	constexpr std::size_t GearHp = 0x60;
	constexpr std::size_t GearAgility = 0x98;
	constexpr uint16 AllCharacters = 0x7FF;
	/** A field map and a formation of its battles. */
	struct FPlace
	{
		uint16 Map = 0;
		uint8 Formation = 0;
	};
	constexpr FPlace Forest{15, 1};
	/** Where the party may board its gears in battle. */
	constexpr FPlace OpenGround{64, 2};
	/** The Rankar's: its event puts Fei in his gear. */
	constexpr FPlace Rankars{24, 15};
	constexpr int32 FrameLimit = 12000;
	/** How many frames a gear that arrives is far above the floor at least. */
	constexpr int32 ArrivalFrames = 10;
	constexpr int32 FeisSlot = 0;
	constexpr uint8 GuardState = 3;
	constexpr uint8 EtherState = 4;
	constexpr uint8 AttackState = 1;
	constexpr uint8 AttackModeState = 5;
	constexpr uint8 FadingAttackModeState = 100;
	constexpr uint8 BoardState = 10;
	constexpr uint8 GearAttackState = 0x10;
	constexpr uint8 ChargeState = 0x12;
	constexpr uint8 SpecialState = 0x18;
	constexpr uint8 EtherList = 1;
	constexpr uint8 SpecialList = 4;
	/** The change's place in the Ether list: after Fei's own, and Big Bang's on the mod's own discs. */
	constexpr uint8 IdsEntry = 8;
	constexpr uint8 ModsEntry = 7;
	constexpr uint8 InfinityLevel = 4;
	constexpr int32 FirstSpecial = 37;
	constexpr std::size_t FeisApPerTurn = FeisSkills + 0x17;
	constexpr std::size_t FirstEnemy = 3;
	constexpr uint16 EnemyHp = 30000;
	/** The show's own records, which are no hits, from this code on; a combo's last. */
	constexpr uint8 FirstShowCode = 0xF0;
	constexpr uint8 TurnEnd = 0xFE;
	/** The rules' handler of the Special that starts Infinity, System Id in Weltall-2. */
	constexpr uint8 InfinityHandler = 5;
	/** Fei's sprite's palettes in VRAM. */
	constexpr int32 PaletteRow = 0x1C0;

	/** What Fei does on a turn; on those past the plan he guards, or charges in his gear. */
	enum class EAct : uint8
	{
		Change,
		Board,
		SystemId,
		Strike,
		Ether,
		Guard,
	};

	/** The battle played: where, by which plan, and what else is asked of it. */
	struct FFight
	{
		FPlace Place;
		/** The turn after which the plan begins; he guards until then. */
		std::size_t PlanFrom = 0;
		std::optional<uint8> Gear = {};
		uint8 Entry = IdsEntry;
		/** The buttons of each Strike in turn. */
		std::span<const std::string_view> Strikes = {};
	};

	/** The battle at one of Fei's command rings. */
	struct FTurnSeen
	{
		FBattleIdsForm Form;
		FBattleIdsStats Stats{};
		uint16 Ep = 0;
		uint8 AttackLevel = 0;
		const FSpriteFile* Sprite = nullptr;
		std::vector<uint16> Palettes;
		/** The parts drawn from the model his gear wears, and from its own. */
		int32 WornParts = 0;
		int32 OwnParts = 0;
		/** How far over the floor his gear's lowest bone was as the gear last appeared or changed what it wears. */
		int32 GearsRise = 0;
		bool bIdsPortrait = false;
		/** What Fei's combo before this ring played: its last hit's code, and what it took from the enemies. */
		uint8 LastHit = 0xFF;
		uint32 Damage = 0;
	};

	uint8 WantedState(EAct Act, bool bInGear)
	{
		switch (Act)
		{
		case EAct::Change:
		case EAct::Ether:
			return EtherState;
		case EAct::Strike:
			return AttackState;
		case EAct::Board:
			return BoardState;
		case EAct::SystemId:
			return SpecialState;
		default:
			return bInGear ? ChargeState : GuardState;
		}
	}

	EPadButton Toward(uint8 State)
	{
		switch (State)
		{
		case AttackState:
			return EPadButton::Right;
		case EtherState:
		case BoardState:
		case SpecialState:
			return EPadButton::Up;
		default:
			return EPadButton::Left;
		}
	}

	/** Whether a picture's pixels lie anywhere in VRAM. */
	bool Holds(std::span<const uint16> Vram, const FVramImage& Picture)
	{
		const std::size_t Width = static_cast<std::size_t>(Picture.Rect.Width);
		const std::size_t Height = static_cast<std::size_t>(Picture.Rect.Height);
		const auto At = [&](std::size_t X, std::size_t Y)
		{
			for (std::size_t Row = 0; Row < Height; ++Row)
			{
				const auto Line = Vram.subspan((Y + Row) * 1024 + X, Width);
				if (!std::equal(Line.begin(), Line.end(), Picture.Units.begin() + static_cast<std::ptrdiff_t>(Row * Width)))
				{
					return false;
				}
			}
			return true;
		};
		for (std::size_t Y = 0; Y + Height <= 512; ++Y)
		{
			for (std::size_t X = 0; X + Width <= 1024; ++X)
			{
				if (At(X, Y))
				{
					return true;
				}
			}
		}
		return false;
	}

	/** How far over the floor a standing gear's lowest bone is. */
	int32 RiseOf(const FBattleObject& Gear)
	{
		int32 Lowest = std::numeric_limits<int32>::min();
		for (const FGearBone& Bone : std::span<const FGearBone>(Gear.Bones).subspan(1))
		{
			Lowest = std::max(Lowest, Bone.World.T[1]);
		}
		return -Lowest;
	}

	FTurnSeen See(const FGameLoop& Loop, const FVramImage& IdsFace)
	{
		const FBattleContext& Battle = Loop.Battle()->Runtime().Context();
		const FBattleShow& Show = Loop.Battle()->Presentation().Show;
		const FBattleCombatant& Fei = Battle.Combatants[FeisSlot];
		FTurnSeen Seen;
		Seen.Form = Battle.IdsForm;
		Seen.Stats = {Fei.Attack, Fei.Defense, Fei.Agility, Fei.Ether, Fei.EtherDefense, Fei.Hit, Fei.Evade};
		Seen.Ep = Fei.Ep;
		Seen.AttackLevel = Fei.AttackLevel;
		if (const FSprite* Sprite = Show.Battle.SlotSprites[FeisSlot])
		{
			Seen.Sprite = Sprite->PrimaryFile;
		}
		const std::span<const uint16> Units = Show.Vram.ConsoleUnits();
		Seen.bIdsPortrait = Holds(Units, IdsFace);
		Seen.Palettes.assign(Units.begin() + PaletteRow * 1024, Units.begin() + PaletteRow * 1024 + 16);
		const FBattleObject* Gear = Show.Objects.Object(FeisSlot);
		if (Gear != nullptr)
		{
			const std::span<const FMdlPart> Worn = Gear->Dress != nullptr ? std::span<const FMdlPart>(Gear->Dress->Model().Model.Parts) : std::span<const FMdlPart>{};
			for (const FBattleDrawnPart& Part : Show.Objects.Frame().Parts)
			{
				if (Part.Slot == FeisSlot)
				{
					const bool bWorn = !Worn.empty() && Part.Part >= Worn.data() && Part.Part < Worn.data() + Worn.size();
					++(bWorn ? Seen.WornParts : Seen.OwnParts);
				}
			}
		}
		return Seen;
	}

	/**
	 * Fight's battle from a new game, Fei alone and quick, knowing Big Bang, with the change on where bChanges:
	 * what is seen at each of his first Turns command rings as he acts by Plan. In his gear from the start where Fight has
	 * one (Weltall's record copied to it). Its entry is the change's place in his Ether list.
	 */
	std::vector<FTurnSeen> Play(const FIso9660& Disc, const FFight& Fight, std::span<const EAct> Plan, std::size_t Turns, bool bChanges)
	{
		const FPlace Place = Fight.Place;
		const std::optional<uint8> Gear = Fight.Gear;
		const uint8 Entry = Fight.Entry;
		auto Opened = FPlayedGame::Open(&Disc, nullptr);
		REQUIRE(Opened);
		auto Started = Opened->Start(0, nullptr);
		REQUIRE(Started);
		FGameSession& Session = **Started;
		const TResult<std::vector<uint8>> Face = IdsPictures::ReadFace(Session.Image(), Session.Index());
		REQUIRE(Face);
		const TResult<FTim> SmallFace = IdsPictures::SmallFace(*Face);
		REQUIRE(SmallFace);
		FPlayerSettings Settings = Session.Settings();
		Settings.Balance.bIdsForm = bChanges;
		Session.SetSettings(Settings);
		FGameState& State = Session.Game();
		State.SetJoinedCharacters(AllCharacters);
		if (Gear)
		{
			REQUIRE(State.CopyGear(FCharacterLooks::Weltall, *Gear));
			REQUIRE(State.SetCharacterGear(FCharacterLooks::Fei, *Gear));
		}
		State.SetParty({0, 0xFF, 0xFF});
		const std::span<uint8> Block = State.Block();
		const auto Set16 = [&Block](std::size_t At, uint16 Value)
		{
			LittleEndian::WriteU16(Block, At, Value);
			LittleEndian::WriteU16(Block, At + 2, Value);
		};
		Set16(FeisRecord + CharacterHp, 9999);
		Set16(FeisRecord + CharacterEp, 99);
		Block[FeisRecord + CharacterAgility] = 20;
		const std::size_t Ridden = GearRecords + Gear.value_or(0) * GearSize;
		Set16(Ridden + GearFuel, 9900);
		LittleEndian::WriteU32(Block, Ridden + GearHp, 99999);
		LittleEndian::WriteU32(Block, Ridden + GearHp + 4, 99999);
		Block[Ridden + GearAgility] = 20;
		// Every ability and Special.
		LittleEndian::WriteU16(Block, FeisSkills + 0x02, 0xFF00);
		LittleEndian::WriteU16(Block, FeisSkills + 0x1A, 0xF000);
		Block[FeisApPerTurn] = 7;

		auto Looped = FGameLoop::EnterField(Session, Place.Map);
		REQUIRE(Looped);
		FGameLoop& Loop = **Looped;
		const auto Frame = [&](FPadState Held)
		{
			const std::vector<FPadState> PerVblank(static_cast<std::size_t>(Loop.VblanksPerFrame()), Opened->PadLike(Held));
			Opened->Unheard->Advance(PsxTiming::FrameSeconds * static_cast<double>(PerVblank.size()));
			return Loop.Frame(PerVblank);
		};
		for (int32 Waited = 0; Waited < 100 && !(Loop.Field() != nullptr && Loop.Field()->Runtime().Context().bFieldRunning); ++Waited)
		{
			REQUIRE_FALSE(Frame({}));
		}
		REQUIRE(Loop.Field() != nullptr);
		State.SetPartySlotInGear(0, Gear ? 1 : 0);
		FEventContext& Context = Loop.Field()->Runtime().Context();
		Context.bBattleRequested = true;
		Context.Requests.bScriptedBattle = true;
		Context.Requests.bLeavingField = true;
		Context.Requests.BattleKind = 0;
		Context.Encounters.Formation = Place.Formation;
		for (int32 Waited = 0; Waited < 8 && Loop.Program() != EGameProgram::Battle; ++Waited)
		{
			REQUIRE_FALSE(Frame({}));
		}

		std::vector<FTurnSeen> Seen;
		bool bAtRing = false;
		int32 GearsRise = 0;
		std::optional<bool> Worn;
		int32 Watched = 0;
		std::size_t Struck = 0;
		bool bStriking = false;
		uint8 LastHit = 0xFF;
		const auto EnemiesHp = [](const FBattleContext& Battle)
		{
			uint32 Hp = 0;
			for (std::size_t Slot = FirstEnemy; Slot < FBattleContext::SlotCount; ++Slot)
			{
				Hp += Battle.Combatants[Slot].Hp;
			}
			return Hp;
		};
		uint32 HpBefore = 0;
		for (int32 Count = 0; Count < FrameLimit; ++Count)
		{
			INFO("frame " << Count << ", after ring " << Seen.size());
			REQUIRE(Loop.Program() == EGameProgram::Battle);
			const FBattleContext& Battle = Loop.Battle()->Runtime().Context();
			const FBattlePartyInput& Party = Battle.Party;
			const EBattlePartyRoutine Top = Party.Depth > 0 ? Party.Routines[Party.Depth - 1].Routine : EBattlePartyRoutine::None;
			// The map's own battles can bring a second member, who only guards.
			const bool bFeisTurn = Party.Actor == FeisSlot;
			const bool bInGear = Battle.ApRecords[Party.Actor].InGear != 0;
			const bool bRingState = bInGear ? Party.MenuState >= GearAttackState && Party.MenuState <= SpecialState
											: Party.MenuState >= 1 && Party.MenuState <= BoardState && Party.MenuState != AttackModeState;
			if (const FBattleObject* FeisGear = Loop.Battle()->Presentation().Show.Objects.Object(FeisSlot))
			{
				if (Worn != (FeisGear->Dress != nullptr))
				{
					Worn = FeisGear->Dress != nullptr;
					Watched = ArrivalFrames;
					GearsRise = 0;
				}
				if (Watched > 0)
				{
					--Watched;
					GearsRise = std::max(GearsRise, RiseOf(*FeisGear));
				}
			}
			const bool bRing = Top == EBattlePartyRoutine::Turn && Party.bIconsShown && Party.ShownState == Party.MenuState && bRingState;
			if (bRing && bFeisTurn && !bAtRing)
			{
				bAtRing = true;
				Seen.push_back(See(Loop, SmallFace->Image));
				Seen.back().GearsRise = GearsRise;
				if (bStriking)
				{
					Seen.back().LastHit = LastHit;
					Seen.back().Damage = HpBefore - EnemiesHp(Battle);
					++Struck;
					bStriking = false;
				}
				if (!Fight.Strikes.empty())
				{
					// The enemies last whatever he does.
					for (std::size_t Slot = FirstEnemy; Slot < FBattleContext::SlotCount; ++Slot)
					{
						FBattleCombatant& Enemy = const_cast<FBattleContext&>(Battle).Combatants[Slot];
						Enemy.Hp = Enemy.Hp != 0 ? EnemyHp : uint16{0};
						Enemy.MaxHp = Enemy.Hp;
					}
					HpBefore = EnemiesHp(Battle);
				}
				if (Seen.size() == Turns)
				{
					return Seen;
				}
			}
			bAtRing = bAtRing && Party.Depth > 0;
			const std::size_t Turn = Seen.empty() ? 0 : Seen.size() - 1;
			const bool bPlanned = bFeisTurn && Turn >= Fight.PlanFrom && Turn - Fight.PlanFrom < Plan.size();
			const EAct Act = bPlanned ? Plan[Turn - Fight.PlanFrom] : EAct::Guard;
			const bool bAttackMode = Party.MenuState == AttackModeState || Party.MenuState == FadingAttackModeState;
			if (bStriking && bFeisTurn && Party.bComboClosed && Battle.Performances[Battle.PerformanceIndex].Code == TurnEnd)
			{
				for (std::size_t Record = 0; Record < Battle.PerformanceIndex; ++Record)
				{
					LastHit = Battle.Performances[Record].Code < FirstShowCode ? Battle.Performances[Record].Code : LastHit;
				}
			}
			FPadState Held;
			if ((Count & 1) == 0)
			{
				if (Party.InputMode == 2 || !Loop.Battle()->Runtime().IsFought())
				{
					Held.Buttons = FPadState::Bit(EPadButton::Cross);
				}
				else if (bRing)
				{
					const uint8 Wanted = WantedState(Act, bInGear);
					Held.Buttons = FPadState::Bit(Party.MenuState == Wanted ? EPadButton::Cross : Toward(Wanted));
				}
				else if (Top == EBattlePartyRoutine::EtherMenu && Party.ListWindow == EtherList && Party.ListScrollWay == 0)
				{
					const int32 Wanted = Act == EAct::Change ? Entry : 0;
					Held.Buttons = FPadState::Bit(Party.List.Cell + 2 * Party.List.TopRow < Wanted ? EPadButton::Right : EPadButton::Cross);
				}
				else if (Top == EBattlePartyRoutine::Turn && bAttackMode && Act == EAct::Strike && Struck < Fight.Strikes.size()
					&& Party.ButtonCount < Fight.Strikes[Struck].size())
				{
					const char Button = Fight.Strikes[Struck][Party.ButtonCount];
					Held.Buttons = FPadState::Bit(Button == 'S' ? EPadButton::Square : Button == 'T' ? EPadButton::Triangle : EPadButton::Cross);
					bStriking = true;
				}
				else if (Top == EBattlePartyRoutine::SpecialMenu && Party.ListWindow == SpecialList)
				{
					const FBattleCommand& Special = Battle.Commands[FBattleContext::GearCommandIndex(FeisSlot, FirstSpecial + Party.List.Cell)];
					Held.Buttons = FPadState::Bit(Special.Handler == InfinityHandler ? EPadButton::Cross : EPadButton::Down);
				}
				else if (Top == EBattlePartyRoutine::SelectTarget)
				{
					Held.Buttons = FPadState::Bit(EPadButton::Cross);
				}
			}
			if (const auto Error = Frame(Held))
			{
				FAIL("frame " << Count << ": " << Error->Message);
			}
		}
		FAIL("the battle ran out of frames at turn " << Seen.size());
		return Seen;
	}
}

TEST_CASE("Fei becomes Id from his Ether list for three turns, his sprite, palettes and portrait Id's, then his own again", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr std::array Plan{EAct::Change};
	const std::vector<FTurnSeen> Seen = Play(*Disc, {Forest}, Plan, 5, true);
	REQUIRE(Seen.size() == 5);
	const FTurnSeen& Before = Seen.front();
	const FTurnSeen& After = Seen.back();
	CHECK_FALSE(Before.Form.bOnFoot);
	CHECK_FALSE(Before.bIdsPortrait);
	for (std::size_t Turn = 1; Turn <= 3; ++Turn)
	{
		INFO("turn " << Turn);
		CHECK(Seen[Turn].Form.bOnFoot);
		CHECK(Seen[Turn].Form.TurnsLeft == 3 - Turn);
		CHECK(Seen[Turn].Sprite != Before.Sprite);
		CHECK(Seen[Turn].Palettes != Before.Palettes);
		CHECK(Seen[Turn].bIdsPortrait);
		CHECK(Seen[Turn].Ep == Before.Ep - 20);
		// Id's in the story's battle with him; a new game's Fei is below him in every one but his agility, set for the test.
		CHECK(Seen[Turn].Stats[0] == 105);
		CHECK(Seen[Turn].Stats[5] == 100);
	}
	CHECK_FALSE(After.Form.bOnFoot);
	CHECK(After.Sprite == Before.Sprite);
	CHECK(After.Palettes == Before.Palettes);
	CHECK(After.Stats == Before.Stats);
	CHECK_FALSE(After.bIdsPortrait);
}

TEST_CASE("Id who boards rides Fei's gear drawn as Id's, in Infinity, until it ends", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr std::array Plan{EAct::Change, EAct::Board};
	const std::vector<FTurnSeen> Seen = Play(*Disc, {OpenGround}, Plan, 5, true);
	REQUIRE(Seen.size() == 5);
	CHECK(Seen[1].Form.bOnFoot);
	// Infinity counts the turn he boards on, as it counts a Special's own.
	for (std::size_t Turn = 2; Turn <= 3; ++Turn)
	{
		INFO("turn " << Turn);
		CHECK_FALSE(Seen[Turn].Form.bOnFoot);
		CHECK(Seen[Turn].Form.bInGear);
		CHECK(Seen[Turn].AttackLevel == InfinityLevel);
		CHECK(Seen[Turn].Stats == Seen[0].Stats);
		CHECK(Seen[Turn].WornParts > 10);
		CHECK(Seen[Turn].OwnParts == 0);
	}
	CHECK_FALSE(Seen[4].Form.bInGear);
	CHECK(Seen[4].AttackLevel == 0);
	CHECK(Seen[4].WornParts == 0);
	CHECK(Seen[4].OwnParts > 10);
}

TEST_CASE("System Id draws the gear of Fei's that used it as Id's until its Infinity ends, with the change on alone", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr std::array Plan{EAct::SystemId};
	const uint8 Gear = GENERATE(FCharacterLooks::Weltall, FCharacterLooks::Weltall2);
	INFO("gear " << static_cast<int32>(Gear));
	const FFight Fight{.Place = Forest, .Gear = Gear};
	const std::vector<FTurnSeen> Seen = Play(*Disc, Fight, Plan, 4, true);
	REQUIRE(Seen.size() == 4);
	CHECK(Seen[0].WornParts == 0);
	// The battle opens with its arrival from above; the change does not make it arrive again.
	CHECK(Seen[0].GearsRise > Seen[1].GearsRise + 400);
	CHECK(std::abs(Seen[1].GearsRise - Seen[3].GearsRise) < 50);
	for (std::size_t Turn = 1; Turn <= 2; ++Turn)
	{
		INFO("turn " << Turn);
		CHECK(Seen[Turn].AttackLevel == InfinityLevel);
		CHECK(Seen[Turn].WornParts > 10);
		CHECK(Seen[Turn].OwnParts == 0);
	}
	CHECK(Seen[3].WornParts == 0);
	CHECK(Seen[3].OwnParts > 10);
	const std::vector<FTurnSeen> Off = Play(*Disc, Fight, Plan, 2, false);
	REQUIRE(Off.size() == 2);
	CHECK(Off[1].AttackLevel == InfinityLevel);
	CHECK(Off[1].WornParts == 0);
}

TEST_CASE("On the System ID mod's own discs Fei changes from its Ether list, whatever Weltall's option", "[Battle][Content]")
{
	REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr std::array Plan{EAct::Change, EAct::Board};
	const std::vector<FTurnSeen> Seen = Play(*Disc, {.Place = OpenGround, .Entry = ModsEntry}, Plan, 3, false);
	REQUIRE(Seen.size() == 3);
	CHECK(Seen[1].Form.bOnFoot);
	CHECK(Seen[1].Sprite != Seen[0].Sprite);
	CHECK(Seen[1].bIdsPortrait);
	CHECK(Seen[2].Form.bInGear);
	CHECK(Seen[2].AttackLevel == InfinityLevel);
}

TEST_CASE("Id who is put in his gear by the story's event rides it as Id too", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	// On the turn before the Rankar's event has Weltall come for him: found by where he first is in it.
	constexpr std::size_t MostTurns = 24;
	const std::vector<FTurnSeen> Plain = Play(*Disc, {Rankars}, {}, MostTurns, true);
	const auto Boarded = std::find_if(Plain.begin(), Plain.end(), [](const FTurnSeen& Turn) { return Turn.OwnParts > 0; });
	REQUIRE(Boarded != Plain.end());
	const std::size_t Before = static_cast<std::size_t>(Boarded - Plain.begin()) - 1;
	constexpr std::array Plan{EAct::Change};
	const std::vector<FTurnSeen> Seen = Play(*Disc, {.Place = Rankars, .PlanFrom = Before - 1}, Plan, Before + 5, true);
	REQUIRE(Seen.size() == Before + 5);
	const auto InGear = std::find_if(Seen.begin(), Seen.end(), [](const FTurnSeen& Turn) { return Turn.WornParts + Turn.OwnParts > 0; });
	REQUIRE(InGear != Seen.end());
	REQUIRE(InGear != Seen.begin());
	CHECK((InGear - 1)->Form.bOnFoot);
	CHECK_FALSE(InGear->Form.bOnFoot);
	CHECK(InGear->Form.bInGear);
	CHECK(InGear->AttackLevel == InfinityLevel);
	CHECK(InGear->WornParts > 10);
	CHECK(InGear->OwnParts == 0);
	CHECK(InGear->Stats == Seen.front().Stats);
	CHECK_FALSE(Seen.back().Form.bInGear);
	CHECK(Seen.back().OwnParts > 10);
}

TEST_CASE("On the System ID mod's own discs System Id's own moves end and the gear becomes Id's", "[Battle][Content]")
{
	constexpr std::array Plan{EAct::SystemId};
	const auto Check = [&Plan](const FIso9660& Disc, uint8 Gear)
	{
		const std::vector<FTurnSeen> Seen = Play(Disc, {.Place = Forest, .Gear = Gear, .Entry = ModsEntry}, Plan, 4, false);
		REQUIRE(Seen.size() == 4);
		for (std::size_t Turn = 1; Turn <= 2; ++Turn)
		{
			INFO("turn " << Turn);
			CHECK(Seen[Turn].AttackLevel == InfinityLevel);
			CHECK(Seen[Turn].WornParts > 10);
			CHECK(Seen[Turn].OwnParts == 0);
		}
		CHECK(Seen[3].WornParts == 0);
		CHECK(Seen[3].OwnParts > 10);
	};
	SECTION("Weltall on the first")
	{
		REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc1);
		Check(*Disc, FCharacterLooks::Weltall);
	}
	SECTION("Weltall-2 on the second")
	{
		REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc2);
		Check(*Disc, FCharacterLooks::Weltall2);
	}
}

TEST_CASE("On the System ID mod's own discs Id strikes with its attacks and Deathblows, and Fei with his own again", "[Battle][Content]")
{
	struct FCase
	{
		EDiscRelease Release;
		/** The code of Black Hole by its buttons. */
		uint8 BlackHole;
	};
	const FCase Case = GENERATE(FCase{EDiscRelease::UsaDisc1, 0x13}, FCase{EDiscRelease::UsaDisc2, 0x30});
	REQUIRE_SYSTEM_ID_DISC(Disc, Case.Release);
	constexpr std::array Plan{EAct::Change, EAct::Strike, EAct::Strike, EAct::Strike, EAct::Strike};
	struct FStrikes
	{
		std::array<std::string_view, 4> Buttons;
		std::array<uint8, 3> Codes;
	};
	// Raijin, Senretsu and Black Hole, then Fei's own; Dive Kick and Black Hole for 6 AP and by other buttons for 7; basic
	// attacks to the last AP, Hagan and Dive Kick for 6.
	const FStrikes Strikes = GENERATE_COPY(FStrikes{{"TX", "TTX", "TTTTX", "TTTTTTT"}, {7, 8, Case.BlackHole}},
		FStrikes{{"SX", "XX", "TSTX", "TTTTTTT"}, {9, Case.BlackHole, static_cast<uint8>(Case.BlackHole + 2)}},
		FStrikes{{"TTTTTTT", "STX", "TSX", "TTTTTTT"}, {0, 12, 11}});
	INFO("disc " << (Case.Release == EDiscRelease::UsaDisc1 ? 1 : 2) << ", first " << Strikes.Buttons[0]);
	const std::vector<FTurnSeen> Seen = Play(*Disc, {.Place = Forest, .Entry = ModsEntry, .Strikes = Strikes.Buttons}, Plan, 6, false);
	REQUIRE(Seen.size() == 6);
	for (std::size_t Turn = 2; Turn <= 4; ++Turn)
	{
		INFO("turn " << Turn);
		CHECK(Seen[Turn - 1].Form.bOnFoot);
		CHECK(Seen[Turn].Damage > 0);
		if (Strikes.Buttons[Turn - 2].back() == 'X')
		{
			CHECK(static_cast<int32>(Seen[Turn].LastHit) == static_cast<int32>(Strikes.Codes[Turn - 2]));
		}
	}
	CHECK_FALSE(Seen[4].Form.bOnFoot);
	CHECK(Seen[4].Sprite == Seen[0].Sprite);
	CHECK(Seen[5].Damage > 0);
}

TEST_CASE("On the System ID mod's own discs Id still casts what Fei knows", "[Battle][Content]")
{
	REQUIRE_SYSTEM_ID_DISC(Disc, EDiscRelease::UsaDisc1);
	constexpr std::array Plan{EAct::Change, EAct::Ether, EAct::Guard, EAct::Board};
	const std::vector<FTurnSeen> Seen = Play(*Disc, {.Place = OpenGround, .Entry = ModsEntry}, Plan, 5, false);
	REQUIRE(Seen.size() == 5);
	CHECK(Seen[2].Form.bOnFoot);
	CHECK(Seen[2].Ep < Seen[1].Ep);
	CHECK(Seen[4].Form.bInGear);
	CHECK(Seen[4].WornParts > 10);
}
