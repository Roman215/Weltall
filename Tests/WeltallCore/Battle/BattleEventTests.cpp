#include "Battle/BattleContext.h"
#include "Battle/BattleEvent.h"
#include "Game/GameState.h"
#include "Game/PsxRandom.h"
#include "Media/GameFileIndex.h"
#include "Media/PsxExecutable.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <memory>
#include <set>
#include <vector>

using namespace Weltall;

namespace
{
	/** A script of the given actors' entry points and code, laid out as the archive's are. */
	std::vector<uint8> MakeScript(std::initializer_list<std::initializer_list<uint16>> Entries, std::initializer_list<uint8> Code)
	{
		std::vector<uint8> Script(BattleEventScript::ActorCountOffset, 0);
		const uint32 Actors = static_cast<uint32>(Entries.size());
		for (int32 Shift = 0; Shift < 32; Shift += 8)
		{
			Script.push_back(static_cast<uint8>(Actors >> Shift));
		}
		for (const auto& Row : Entries)
		{
			std::vector<uint16> Points(Row);
			Points.resize(BattleEventScript::EntryCount, 0);
			for (const uint16 Point : Points)
			{
				Script.push_back(static_cast<uint8>(Point));
				Script.push_back(static_cast<uint8>(Point >> 8));
			}
		}
		Script.insert(Script.end(), Code);
		return Script;
	}

	/** One message, "A", in a table of the kernel's format. */
	const std::vector<uint8> OneMessage = {0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x01, 0x01, 0x21, 0x00};

	struct FEventBattle
	{
		FGameState State;
		FPsxRandom Random{7};
		std::unique_ptr<FBattleContext> Context = std::make_unique<FBattleContext>();
		std::vector<uint8> Script;
		int32 Frames = 0;

		explicit FEventBattle(std::vector<uint8> InScript, const FBattleEventOptions& Options = FBattleEventOptions::Original(),
			EBattleMessageLayout Layout = EBattleMessageLayout::Original, const std::vector<uint8>& Messages = OneMessage)
			: Script(std::move(InScript))
		{
			Context->GameState = &State;
			Context->Random = &Random;
			Context->EventOptions = Options;
			BeginBattleEvent(*Context, Script, Messages, Layout);
			Finish();
		}

		/** The routine to its end, counting its frames. */
		void Finish()
		{
			while (StepBattleEvent(*Context))
			{
				++Frames;
			}
		}

		void Run()
		{
			BeginBattleEventRun(*Context);
			Finish();
		}
	};
}

namespace
{
	/**
	 * Actor 0: Start actor 1 script 2, StartWaitDone actor 2 script 2, var 7 = 1, Return, End. Actors 1 and 2's
	 * scripts 2 count vars 5 and 6; every idle script returns.
	 */
	std::vector<uint8> StartThenWaitedStart()
	{
		return MakeScript({{0x0000, 0x0016}, {0x0016, 0x0016, 0x000E}, {0x0016, 0x0016, 0x0012}},
			{0x03, 0x01, 0x62, 0x05, 0x02, 0x62, 0x06, 0x0E, 0x00, 0x01, 0x00, 0x40, 0x22, 0x00,
			 0x0D, 0x0A, 0x00, 0x00,
			 0x0D, 0x0C, 0x00, 0x00,
			 0x22, 0x00});
	}
}

namespace
{
	/**
	 * Actor 0: SetWindow (its operands literals) at the automatic place (or X from the left), 12 wide and 6 lines with
	 * WindowStyle, ShowMessage 0 with Portrait, Return, End.
	 */
	std::vector<uint8> WindowThenMessage(uint8 Portrait, uint16 X = 0, uint8 WindowStyle = 0)
	{
		return MakeScript({{0x0000}},
			{0x1A, static_cast<uint8>(X), static_cast<uint8>(0x80 | X >> 8), 0x00, 0x80, 0x0C, 0x80, 0x06, 0x80, WindowStyle, 0x80,
			 0x19, Portrait, 0x00, 0x00, 0x00,
			 0x22, 0x00});
	}

	/** The event's run until its message's text is made (as its window has grown), at most a second. */
	const FBattleEventWork& RunToMessage(FEventBattle& Battle)
	{
		BeginBattleEventRun(*Battle.Context);
		for (int32 Frame = 0; Frame < 60 && !Battle.Context->Event.bMessageShown && StepBattleEvent(*Battle.Context); ++Frame)
		{
		}
		REQUIRE(Battle.Context->Fault == EBattleFault::None);
		REQUIRE(Battle.Context->Event.bMessageShown);
		return Battle.Context->Event;
	}
}

TEST_CASE("A battle event's message window counts its width in letters and its text window keeps the lines asked for", "[Battle]")
{
	FEventBattle Battle(WindowThenMessage(0xFF));
	const FBattleEventWork& Event = RunToMessage(Battle);
	// 12 letters of 12 pixels and the window's 24 pixels of edges, centred: 160 - 84, and the text 12 pixels in.
	CHECK(Event.TextX == 88u);
	CHECK(Event.Text->WidthUnits() == 12 * 3 + 1);
	CHECK(Event.Text->Lines() == 6);
	CHECK(Event.Window.Lines == 6);
}

TEST_CASE("With Perfect Works' scripts a message window counts its width in 4-pixel columns", "[Battle]")
{
	FEventBattle Battle(WindowThenMessage(0xFF), FBattleEventOptions::Original(), EBattleMessageLayout::PerfectWorks);
	const FBattleEventWork& Event = RunToMessage(Battle);
	// 12 columns of 4 pixels: 160 - 36, and the text 12 pixels in.
	CHECK(Event.TextX == 136u);
	CHECK(Event.Text->WidthUnits() == 12 + 1);
	CHECK(Event.Text->Lines() == 6);
}

TEST_CASE("In the Russian translation a battle event's message is typed twice as fast, its window the game's own", "[Battle]")
{
	FEventBattle Usa(WindowThenMessage(0));
	FEventBattle Russian(WindowThenMessage(0), FBattleEventOptions::Original(), EBattleMessageLayout::Russian);
	const FBattleEventWork& Theirs = RunToMessage(Usa);
	const FBattleEventWork& Its = RunToMessage(Russian);
	CHECK(Theirs.Text->State().BaseSpeed == 1);
	CHECK(Its.Text->State().BaseSpeed == 2);
	CHECK(Its.TextX == Theirs.TextX);
	CHECK(Its.TextY == Theirs.TextY);
	CHECK(Its.Text->WidthUnits() == Theirs.Text->WidthUnits());
	CHECK(Its.Text->Lines() == Theirs.Text->Lines());
}

TEST_CASE("With Perfect Works' scripts a message beside a portrait has 4 lines", "[Battle]")
{
	FEventBattle Battle(WindowThenMessage(0), FBattleEventOptions::Original(), EBattleMessageLayout::PerfectWorks);
	const FBattleEventWork& Event = RunToMessage(Battle);
	// The portrait's 64 pixels widen the centred window (160 - 68), and the text starts past it and 12 pixels in.
	CHECK(Event.TextX == 168u);
	CHECK(Event.Text->Lines() == 4);
	CHECK(Event.Window.Lines == 4);
	CHECK(Event.bPortraitShown);
}

TEST_CASE("Fitted to its text, a battle event's message box is as large as its widest line and tallest page need", "[Battle]")
{
	const auto Shown = [](std::vector<uint8> Script, EBattleMessageLayout Layout = EBattleMessageLayout::Original)
	{
		FEventBattle Battle(std::move(Script), FBattleEventOptions::Original(), Layout);
		Battle.Context->MessageBoxes = EBattleMessageBoxes::Fitted;
		const FBattleEventWork& Event = RunToMessage(Battle);
		return std::array<int32, 4>{static_cast<int32>(Event.TextX), static_cast<int32>(Event.TextY), Event.Text->WidthUnits(), Event.Text->Lines()};
	};
	// The one letter's 8 pixels and the 24 of the edges, centred: 160 - 16, the text 12 pixels in, one line.
	CHECK(Shown(WindowThenMessage(0xFF)) == std::array<int32, 4>{156, 24, 3, 1});
	CHECK(Shown(WindowThenMessage(0xFF), EBattleMessageLayout::PerfectWorks) == std::array<int32, 4>{156, 24, 3, 1});
	// Beside a portrait: its 64 pixels wider, and the four lines it is tall.
	CHECK(Shown(WindowThenMessage(0)) == std::array<int32, 4>{188, 24, 3, 4});
	// At a place of its own (100 to 268) it keeps the middle; at the screen's right it stays on the screen.
	CHECK(Shown(WindowThenMessage(0xFF, 100)) == std::array<int32, 4>{180, 24, 3, 1});
	CHECK(Shown(WindowThenMessage(0xFF, 288)) == std::array<int32, 4>{292, 24, 3, 1});
	// Text alone, with no box around it (style 8), stays where its script puts it.
	CHECK(Shown(WindowThenMessage(0xFF, 0, 8)) == std::array<int32, 4>{88, 24, 37, 6});

	// Six lines at the bottom: 98 pixels tall, it ends where a box of four lines there does (212).
	const std::vector<uint8> SixLines = {0x00, 0x00, 0x00, 0x00, 0x08, 0x00, 0x01, 0x06, 0x21, 0x01, 0x21, 0x01, 0x21, 0x01, 0x21, 0x01, 0x21, 0x01, 0x21, 0x00};
	FEventBattle Tall(WindowThenMessage(0xFF, 0, 4), FBattleEventOptions::Original(), EBattleMessageLayout::Original, SixLines);
	Tall.Context->MessageBoxes = EBattleMessageBoxes::Fitted;
	const FBattleEventWork& Event = RunToMessage(Tall);
	CHECK(Event.TextY == 212u - 98u + 8u);
	CHECK(Event.Text->Lines() == 6);
}

TEST_CASE("Every battle event's message on the disc fits the screen in a box of its own size, and is typed there without a scroll", "[Battle][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const FMesResident Resident = Testing::LoadMesResident(*Disc);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Archive = FBattleEventArchive::Load(Disc->Image(), *Index);
	REQUIRE(Archive);
	// Every name five wide letters long.
	struct FNames final : IMesGameState
	{
		std::array<uint8, 6> Letters{0x2C, 0x2C, 0x2C, 0x2C, 0x2C, 0x00};
		std::span<const uint8> Name(int32) const override { return Letters; }
		uint8 PartyName(int32) const override { return 0; }
	} Names;
	const FMesContext Context{&Resident.Font, &Resident.NameTables, &Names, {1, 0, 3, 2, 4, 5, 6, 7}, {}, EMesTextSpeed::Original};
	constexpr int32 MostBesidePortrait = 54;
	int32 Messages = 0;
	int32 Widest = 0;
	int32 Tallest = 0;
	for (int32 Number = 0; Number < Archive->Count(); ++Number)
	{
		const auto Table = FMessageTable::Parse(Archive->Messages(Number));
		if (!Table)
		{
			continue;
		}
		for (int32 Message = 0; Message < Table->Count(); ++Message)
		{
			if (Table->StartsPastBytes(Message))
			{
				continue;
			}
			INFO("event " << Number << ", message " << Message);
			const FMesExtent Extent = MeasureMessage(Context, Table->String(Message), MostBesidePortrait);
			Widest = std::max(Widest, Extent.WidthUnits);
			Tallest = std::max(Tallest, Extent.Lines);
			++Messages;
			FMesContext Typing = Context;
			Typing.Speed = EMesTextSpeed::Instant;
			FMesWindow Window(Extent.WidthUnits, Extent.Lines);
			Window.Queue(Table->String(Message));
			for (int32 Tick = 0; Tick < 4000; ++Tick)
			{
				Window.Update(Typing);
				REQUIRE(Window.State().LinesTyped < Extent.Lines);
				if (Window.IsStopped())
				{
					Window.Continue();
				}
				if (!Window.HasText())
				{
					break;
				}
			}
			CHECK_FALSE(Window.HasText());
		}
	}
	CHECK(Messages > 300);
	CHECK(Widest <= MostBesidePortrait);
	CHECK(Tallest <= 6);
	CAPTURE(Messages, Widest, Tallest);
	CHECK(Widest > 40);
}

TEST_CASE("A waited start of a script the actor has just started on another actor is skipped in the original", "[Battle]")
{
	FEventBattle Battle(StartThenWaitedStart());
	FBattleContext& Context = *Battle.Context;
	for (int32 Hook = 0; Hook < 3; ++Hook)
	{
		Battle.Run();
		REQUIRE(Context.Fault == EBattleFault::None);
	}
	CHECK(Context.EventVariables[5] == 1);
	CHECK(Context.EventVariables[6] == 0);
	CHECK(Context.EventVariables[7] == 1);
}

TEST_CASE("With the fix a waited start starts the script of the actor it names", "[Battle]")
{
	FEventBattle Battle(StartThenWaitedStart(), FBattleEventOptions{});
	FBattleContext& Context = *Battle.Context;
	for (int32 Hook = 0; Hook < 3; ++Hook)
	{
		Battle.Run();
		REQUIRE(Context.Fault == EBattleFault::None);
	}
	CHECK(Context.EventVariables[5] == 1);
	CHECK(Context.EventVariables[6] == 1);
	CHECK(Context.EventVariables[7] == 1);
}

namespace
{
	/**
	 * Actor 0's opening starts actor 1's script 2, which performs slot 0's sequence 9 and counts var 6, and returns before it
	 * is over; its next run performs the same slot's sequence 1Fh, counts var 5 and returns.
	 */
	std::vector<uint8> MoveOutlastingItsScene()
	{
		return MakeScript({{0x0000, 0x0005}, {0x001C, 0x001C, 0x0011}},
			{0x03, 0x01, 0x62, 0x22, 0x00,
			 0x23, 0xF3, 0x80, 0xF6, 0x80, 0x1F, 0x80, 0x0D, 0x0A, 0x00, 0x22, 0x00,
			 0x23, 0xF3, 0x80, 0xF6, 0x80, 0x09, 0x80, 0x0D, 0x0C, 0x00, 0x00,
			 0x00});
	}

	/** The run after the opening, at most two seconds of it: whether it ends. The show reports the end of actor 0's own move half a second in. */
	bool RunNextScene(FEventBattle& Battle)
	{
		FBattleContext& Context = *Battle.Context;
		BeginBattleEventRun(Context);
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			if (!StepBattleEvent(Context))
			{
				return true;
			}
			if (Frame == 15 && Context.Event.Records[0].PerformActor == 0)
			{
				FinishBattleEventPerform(Context, 0);
			}
		}
		return false;
	}
}

TEST_CASE("In the original a move cut off between an event's scenes holds the next scene for good", "[Battle]")
{
	FEventBattle Battle(MoveOutlastingItsScene());
	Battle.Run();
	CutBattleEventPerform(*Battle.Context, 0);
	CHECK_FALSE(RunNextScene(Battle));
	CHECK(Battle.Context->EventVariables[5] == 0);
	CHECK(Battle.Context->EventVariables[6] == 0);
}

TEST_CASE("In the original a move that ends between an event's scenes passes for the next scene's first", "[Battle]")
{
	FEventBattle Battle(MoveOutlastingItsScene());
	Battle.Run();
	FinishBattleEventPerform(*Battle.Context, 0);
	CHECK(RunNextScene(Battle));
	CHECK(Battle.Context->EventVariables[5] == 1);
	// Actor 0 took the end of actor 1's move: its own never began.
	CHECK(Battle.Context->Event.Records[0].PerformActor == 1);
}

TEST_CASE("With the fix a move cut off or over between an event's scenes is over for the instruction that began it alone", "[Battle]")
{
	const bool bCut = GENERATE(true, false);
	FEventBattle Battle(MoveOutlastingItsScene(), FBattleEventOptions{});
	Battle.Run();
	bCut ? CutBattleEventPerform(*Battle.Context, 0) : FinishBattleEventPerform(*Battle.Context, 0);
	CHECK(RunNextScene(Battle));
	CHECK(Battle.Context->EventVariables[5] == 1);
	CHECK(Battle.Context->EventVariables[6] == 1);
	CHECK(Battle.Context->Event.Records[0].PerformActor == 0);
}

TEST_CASE("SetOrder moves the actor to the front and steps over the byte after its operand", "[Battle]")
{
	// Actor 1: SetOrder FEh, then a byte the pc passes (an Inc's opcode, which would count var 1), Inc var 2,
	// Return, End.
	FEventBattle Battle(MakeScript({{0x0000, 0x0000}, {0x0001, 0x0001}},
		{0x00,
		 0x2C, 0xFE, 0x0D, 0x0D, 0x04, 0x00, 0x22, 0x00}));
	FBattleContext& Context = *Battle.Context;
	Battle.Run();
	REQUIRE(Context.Fault == EBattleFault::None);
	CHECK(Context.Event.Order[0] == 1);
	CHECK(Context.Event.Order[1] == 0);
	CHECK(Context.EventVariables[1] == 0);
	CHECK(Context.EventVariables[2] >= 1);
}

TEST_CASE("Battle events stop where the game would hang or read past its data", "[Battle]")
{
	SECTION("a message whose window opens at its size before any window has grown")
	{
		// The default window style (1F0h) draws the window at its size, and the message waits for a growth nothing starts.
		FEventBattle Battle(MakeScript({{0x0000, 0x0000}}, {0x18, 0x00, 0x00, 0x00, 0x22, 0x00}));
		Battle.Run();
		CHECK(Battle.Context->Fault == EBattleFault::EventHangs);
	}
	SECTION("an opcode past the handlers")
	{
		FEventBattle Battle(MakeScript({{0x0000, 0x0000}}, {0x4C, 0x22, 0x00}));
		Battle.Run();
		CHECK(Battle.Context->Fault == EBattleFault::UnknownEventOpcode);
	}
	SECTION("a variable past the event's 512")
	{
		FEventBattle Battle(MakeScript({{0x0000, 0x0000}}, {0x0D, 0x00, 0x04, 0x22, 0x00}));
		Battle.Run();
		CHECK(Battle.Context->Fault == EBattleFault::EventVariableOutsideWork);
	}
	SECTION("a script with more actors than the work has records")
	{
		std::vector<uint8> Script(BattleEventScript::ActorCountOffset, 0);
		Script.insert(Script.end(), {17, 0, 0, 0});
		Script.resize(Script.size() + 17 * 16 + 1, 0);
		FEventBattle Battle(Script);
		CHECK(Battle.Context->Fault == EBattleFault::EventRecordOutsideWork);
	}
}

TEST_CASE("Every battle event script on the disc decodes along every thread", "[Battle]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	const auto Executable = ReadBootExecutable(*Disc);
	REQUIRE(Executable);
	const auto Index = FGameFileIndex::Read(*Executable);
	REQUIRE(Index);
	const auto Archive = FBattleEventArchive::Load(Disc->Image(), *Index);
	REQUIRE(Archive);
	REQUIRE(Archive->Count() == 48);
	for (int32 Number = 0; Number < Archive->Count(); ++Number)
	{
		INFO("script " << Number);
		const std::span<const uint8> Script = Archive->Script(Number);
		REQUIRE(Script.size() > BattleEventScript::EntriesOffset);
		const uint32 Actors = Script[0x40] | Script[0x41] << 8 | Script[0x42] << 16 | static_cast<uint32>(Script[0x43]) << 24;
		REQUIRE(Actors >= 1);
		REQUIRE(Actors <= 16);
		const std::size_t CodeStart = BattleEventScript::EntriesOffset + 0x10 * Actors;
		REQUIRE(CodeStart < Script.size());
		const std::span<const uint8> Code = Script.subspan(CodeStart);
		std::vector<std::size_t> Pending{0};
		for (uint32 Actor = 0; Actor < Actors; ++Actor)
		{
			for (int32 Entry = 0; Entry < BattleEventScript::EntryCount; ++Entry)
			{
				const std::size_t At = BattleEventScript::EntriesOffset + 0x10 * Actor + 2 * static_cast<std::size_t>(Entry);
				Pending.push_back(static_cast<std::size_t>(Script[At] | Script[At + 1] << 8));
			}
		}
		std::set<std::size_t> Starts;
		std::set<std::size_t> Inside;
		while (!Pending.empty())
		{
			std::size_t Offset = Pending.back();
			Pending.pop_back();
			while (!Starts.contains(Offset))
			{
				REQUIRE(Offset < Code.size());
				const uint8 Opcode = Code[Offset];
				const std::size_t Length = BattleEventScript::InstructionLength(Opcode);
				REQUIRE(Length != 0);
				REQUIRE(Offset + Length <= Code.size());
				Starts.insert(Offset);
				for (std::size_t Byte = Offset + 1; Byte < Offset + Length; ++Byte)
				{
					Inside.insert(Byte);
				}
				uint16 Target = 0;
				if (BattleEventScript::JumpTarget(Code, Offset, Target))
				{
					Pending.push_back(Target);
				}
				if (Opcode == 0x00 || Opcode == 0x01)
				{
					break;
				}
				Offset += Length;
			}
		}
		for (const std::size_t Start : Starts)
		{
			CHECK_FALSE(Inside.contains(Start));
		}
	}
	CHECK(Archive->Script(0)[BattleEventScript::EntriesOffset + 0x10 * Archive->Script(0)[0x40]] == 0x37);
}
