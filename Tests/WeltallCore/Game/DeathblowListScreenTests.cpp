#include "Game/DeathblowListScreen.h"

#include "Game/GameState.h"
#include "Game/GameStateNames.h"
#include "Menu/MenuSpriteSheet.h"
#include "Menu/OptionsText.h"
#include "Support/GameDiscs.h"
#include "Support/GameText.h"
#include "Text/MesCharacters.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

using namespace Weltall;

namespace
{
	constexpr std::array<uint16, 32> TextClut{};
	constexpr std::array<uint8, 3> WindowColour{136, 118, 84};
	using EState = FListedDeathblow::EState;

	std::vector<uint8> Encode(std::string_view Text)
	{
		std::vector<uint8> Bytes;
		for (std::size_t At = 0; At < Text.size(); ++At)
		{
			Bytes.push_back(FMesCharacters::Plain().CodeAt(Text.substr(At))->Code.Code);
		}
		Bytes.push_back(0x00);
		return Bytes;
	}

	/** A sheet with the command ring's four face buttons, each a picture of 12 x 12 about its middle. */
	FMenuSpriteSheet RingSheet()
	{
		constexpr int32 FirstButton = 0x0B;
		FMenuSpriteSheet Sheet;
		for (int32 Button = 0; Button < 4; ++Button)
		{
			FMenuSpritePart Part;
			Part.U = static_cast<uint8>(Button * 12);
			Part.Width = 12;
			Part.Height = 12;
			Part.X = -6;
			Part.Y = -6;
			Sheet.SetFrame(FirstButton + Button, {Part});
		}
		return Sheet;
	}

	std::vector<FMemberDeathblows> TwoMembers()
	{
		std::vector<FMemberDeathblows> Members(2);
		Members[0].Slot = 0;
		Members[0].Character = 0;
		Members[0].Deathblows[0] = {EState::Learned, Encode("Raijin"), {2, 3, 0}, 5, 0};
		Members[0].Deathblows[2] = {EState::Learning, Encode("Hagan"), {}, 0, 80};
		Members[1].Slot = 2;
		Members[1].Character = 2;
		return Members;
	}

	struct FShownList
	{
		explicit FShownList(const FIso9660& Disc, uint8 Slot, std::vector<FMemberDeathblows> Members = TwoMembers()) : Resident(Testing::LoadMesResident(Disc))
		{
			FMesContext Text;
			Text.Font = &Resident.Font;
			Text.Tables = &Resident.NameTables;
			Text.State = &Names;
			Screen = std::make_unique<FDeathblowListScreen>(std::move(Members), Slot, Text, TextClut, WindowColour, false, Sheet);
			// The buttons held as it opens are looked at once.
			REQUIRE(Screen->Update({}));
			Build();
		}

		bool Press(EPadButton Button)
		{
			const bool bOpen = Screen->Update({FPadState::Bit(Button)}) && Screen->Update({});
			Build();
			return bOpen;
		}

		void Build() { Screen->Build(List, Cells); }

		std::size_t Texts() const
		{
			return static_cast<std::size_t>(std::count_if(List.Primitives.begin(), List.Primitives.end(), [](const FDrawPrimitive& Part) { return Part.Texture.has_value(); }));
		}

		FMesResident Resident;
		FGameState State;
		FGameStateNames Names{State};
		FMenuSpriteSheet Sheet = RingSheet();
		std::unique_ptr<FDeathblowListScreen> Screen;
		FDrawList List;
		std::vector<FTextButtonCell> Cells;
	};
}

TEST_CASE("The Deathblow list shows a learned one's buttons and AP and a learning one's percentage and bar", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownList Shown(*Disc, 0);
	// Weak, Strong and Fierce, by their logical buttons, each in the next column of the first row.
	const std::span<const FMenuPrimitive> Buttons = Shown.Screen->Buttons();
	REQUIRE(Buttons.size() == 3);
	constexpr std::array<uint16, 3> Roles{0x80, 0x10, 0x20};
	for (std::size_t Button = 0; Button < Buttons.size(); ++Button)
	{
		CHECK(Buttons[Button].ButtonRole == Roles[Button]);
		CHECK(Buttons[Button].Corners[0].X == FDeathblowListScreen::PressesX + static_cast<int32>(Button) * FDeathblowListScreen::PressStep);
		CHECK(Buttons[Button].Corners[0].Y == FDeathblowListScreen::FirstRowY);
	}
	// The member's name, L1 and R1, two names, the AP and the percentage.
	CHECK(Shown.Texts() == 7);
	const auto Bar = std::find_if(Shown.List.Primitives.begin(), Shown.List.Primitives.end(), [](const FDrawPrimitive& Part) { return Part.bGouraud && !Part.bSpansDisplay; });
	REQUIRE(Bar != Shown.List.Primitives.end());
	CHECK(Bar->Corners[1].X - Bar->Corners[0].X == FDeathblowListScreen::BarLength * 80 / 100);
	CHECK(Bar->Corners[0].Y > FDeathblowListScreen::FirstRowY + 2 * FDeathblowListScreen::RowHeight);
	// The two hints are the shoulder buttons, whichever the player has them on.
	REQUIRE(Shown.Cells.size() == 2);
	CHECK(Shown.Cells[0].Button == EPadButton::L1);
	CHECK(Shown.Cells[1].Button == EPadButton::R1);
}

TEST_CASE("The Deathblow list opens at the acting member, goes round the others and closes", "[Game][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FShownList Shown(*Disc, 2);
	CHECK(Shown.Screen->ShownSlot() == 2);
	// Nothing learned yet: the member's name, the two hints and the line that says so.
	CHECK(Shown.Texts() == 4);
	CHECK(Shown.Screen->Buttons().empty());
	for (const EPadButton Button : {EPadButton::R1, EPadButton::L1, EPadButton::Left, EPadButton::Right})
	{
		const uint8 Before = Shown.Screen->ShownSlot();
		CHECK(Shown.Press(Button));
		CHECK(Shown.Screen->ShownSlot() != Before);
	}
	CHECK_FALSE(Shown.Press(EPadButton::Circle));

	std::vector<FMemberDeathblows> Alone = TwoMembers();
	Alone.pop_back();
	FShownList One(*Disc, 1, Alone);
	CHECK(One.Screen->ShownSlot() == 0);
	CHECK(One.Cells.empty());
	CHECK(One.Press(EPadButton::R1));
	CHECK(One.Screen->ShownSlot() == 0);

	// A button held as the list opens closes it only once pressed again.
	FMesContext Text;
	Text.Font = &One.Resident.Font;
	Text.State = &One.Names;
	FDeathblowListScreen Held(TwoMembers(), 0, Text, TextClut, WindowColour, false, One.Sheet);
	const FPadState Confirm{FPadState::Bit(EPadButton::Cross)};
	CHECK(Held.Update(Confirm));
	CHECK(Held.Update(Confirm));
	CHECK(Held.Update({}));
	CHECK_FALSE(Held.Update(Confirm));
}
