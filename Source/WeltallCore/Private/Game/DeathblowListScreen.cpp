#include "Game/DeathblowListScreen.h"

#include "Battle/Show/BattleHudButtons.h"
#include "Menu/MenuSpriteSheet.h"
#include "Menu/OptionsText.h"
#include "Text/MesCharacters.h"
#include "Text/MesFont.h"
#include "Text/MesRender.h"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** The columns: the names' left edge, the AP's; a member's name over them, centred, with L1 and R1 at its sides. */
		constexpr int32 NameX = 40;
		constexpr int32 CostX = 164;
		constexpr int32 PercentX = FDeathblowListScreen::PressesX + FDeathblowListScreen::BarLength + 4;
		constexpr int32 MiddleX = 160;
		constexpr int32 TitleY = 12;
		constexpr int32 HintDistance = 76;
		constexpr int32 EmptyY = 112;
		/** The bar within its row, green fading to black downward as the Skills screen's. */
		constexpr int16 BarTop = 3;
		constexpr int16 BarHeight = 8;
		constexpr FDrawColor BarGreen{0, 0xFF, 0};
		constexpr FDrawColor Black{0, 0, 0};

		/**
		 * The pictures: each line typed as the kernel types a window's, two a strip of 13 rows (one in each half of the 4-bit
		 * texels), the names from VRAM's corner, the numbers in the page beside them; the palettes for even and odd lines below.
		 */
		constexpr int32 PageUnits = 64;
		constexpr int32 NameUnits = 48;
		constexpr int32 NumberUnits = 12;
		constexpr int32 StripRows = FMesFont::CellHeight;
		constexpr int32 ClutY = 496;
		constexpr int32 OddClutX = 16;
		constexpr int32 TitleLine = CharacterSkills::DeathblowCount;
		constexpr int32 PreviousLine = TitleLine + 1;
		constexpr int32 NextLine = TitleLine + 2;
		constexpr int32 StripCount = NextLine / 2 + 1;

		/** A clip far past any display's edge, on the 320 x 224 screen's scale: a fill spanning the display reaches all of it. */
		constexpr int16 Beyond = 8192;
		constexpr FScreenRect WholeDisplay{-Beyond, -Beyond, 320 + 2 * Beyond, 224 + 2 * Beyond};

		constexpr uint16 PreviousBits = FPadState::Bit(EPadButton::L1) | FPadState::Bit(EPadButton::Left);
		constexpr uint16 NextBits = FPadState::Bit(EPadButton::R1) | FPadState::Bit(EPadButton::Right);
		constexpr uint16 CloseBits = FPadState::Bit(EPadButton::Cross) | FPadState::Bit(EPadButton::Circle);

		/** The command ring's pictures of the four face buttons, and the logical button each kind of attack is on. */
		constexpr int32 FirstRingButton = 0x0B;
		constexpr int32 LastRingButton = 0x0E;
		constexpr int32 FullScale = 0x1000;

		uint16 RoleOfPress(uint8 Press)
		{
			constexpr uint8 Weak = 2;
			constexpr uint8 Strong = 3;
			return Press == Weak ? 0x80 : Press == Strong ? 0x10 : 0x20;
		}

		std::vector<FVramImage> BlankStrips(int32 X, int32 Units)
		{
			std::vector<FVramImage> Strips(static_cast<std::size_t>(StripCount));
			for (int32 Strip = 0; Strip < StripCount; ++Strip)
			{
				FVramImage& Image = Strips[static_cast<std::size_t>(Strip)];
				Image.Rect = {static_cast<int16>(X), static_cast<int16>(Strip * StripRows), static_cast<int16>(Units), StripRows};
				Image.Blank(static_cast<std::size_t>(Units * StripRows));
			}
			return Strips;
		}
	}

	FDeathblowListScreen::FDeathblowListScreen(std::vector<FMemberDeathblows> InMembers, uint8 ShownSlot, const FMesContext& InText,
		std::span<const uint16, 32> TextClut, std::array<uint8, 3> InWindowColour, bool bInJapaneseCommands, const FMenuSpriteSheet& InSheet)
		: Members(std::move(InMembers)), Text(InText), WindowColour(InWindowColour), bJapaneseCommands(bInJapaneseCommands), Sheet(InSheet),
		  NameTyping(NameUnits - 1, 1), NumberTyping(NumberUnits - 1, 1)
	{
		const auto At = std::find_if(Members.begin(), Members.end(), [ShownSlot](const FMemberDeathblows& Member) { return Member.Slot == ShownSlot; });
		Shown = At != Members.end() ? static_cast<std::size_t>(At - Members.begin()) : 0;
		PictureVram.Upload({{0, ClutY, 32, 1}, std::vector<uint16>(TextClut.begin(), TextClut.end())});
		ShowMember();
	}

	bool FDeathblowListScreen::Update(FPadState Held)
	{
		// What was held as the screen opened counts once it has been let go.
		const uint16 Pressed = bFirstFrame ? 0 : static_cast<uint16>(Held.Buttons & ~Previous);
		bFirstFrame = false;
		Previous = Held.Buttons;
		if ((Pressed & CloseBits) != 0)
		{
			return false;
		}
		if (Members.size() > 1 && (Pressed & (PreviousBits | NextBits)) != 0)
		{
			Shown = (Shown + ((Pressed & NextBits) != 0 ? 1 : Members.size() - 1)) % Members.size();
			ShowMember();
		}
		return true;
	}

	std::vector<uint8> FDeathblowListScreen::Codes(std::string_view Plain) const
	{
		std::vector<uint8> Codes;
		while (!Plain.empty())
		{
			const auto [Glyph, Bytes] = PlainCodeAt(*Text.Font, Plain);
			Plain.remove_prefix(Bytes);
			if (Glyph.Lead != 0)
			{
				Codes.push_back(Glyph.Lead);
			}
			Codes.push_back(Glyph.Code);
		}
		Codes.push_back(0);
		return Codes;
	}

	FDeathblowListScreen::FTyped& FDeathblowListScreen::Type(std::span<const uint8> String, int32 Line, bool bNumbers, int32 X, int32 Y)
	{
		FVramImage& Strip = (bNumbers ? NumberStrips : NameStrips)[static_cast<std::size_t>(Line / 2)];
		const int32 Width = RenderMesString(Text, bNumbers ? NumberTyping : NameTyping, String, Strip, Line & 1);
		return Lines.emplace_back(FTyped{X, Y, std::min(Width, (bNumbers ? NumberUnits : NameUnits) * 4), Line, bNumbers});
	}

	void FDeathblowListScreen::ShowMember()
	{
		NameStrips = BlankStrips(0, NameUnits);
		NumberStrips = BlankStrips(PageUnits, NumberUnits);
		Lines.clear();
		Bars.clear();
		ButtonPictures.clear();
		Hints.clear();
		const FMemberDeathblows& Member = Members[Shown];
		FTyped& Title = Type(Text.State->Name(Member.Character), TitleLine, false, MiddleX, TitleY);
		Title.X -= Title.Width / 2;
		if (Members.size() > 1)
		{
			Type(Codes("L1"), PreviousLine, false, MiddleX - HintDistance, TitleY);
			Hints.emplace_back(Lines.size() - 1, EPadButton::L1);
			FTyped& Next = Type(Codes("R1"), NextLine, false, MiddleX + HintDistance, TitleY);
			Next.X -= Next.Width;
			Hints.emplace_back(Lines.size() - 1, EPadButton::R1);
		}
		bool bAny = false;
		for (int32 Row = 0; Row < CharacterSkills::DeathblowCount; ++Row)
		{
			const FListedDeathblow& Deathblow = Member.Deathblows[static_cast<std::size_t>(Row)];
			const int32 Y = FirstRowY + Row * RowHeight;
			if (Deathblow.State == FListedDeathblow::EState::Hidden)
			{
				continue;
			}
			bAny = true;
			Type(Deathblow.Name, Row, false, NameX, Y);
			if (Deathblow.State == FListedDeathblow::EState::Learning)
			{
				Type(Codes(std::to_string(Deathblow.Percent) + "%"), Row, true, PercentX, Y);
				Bars.push_back({static_cast<int16>(PressesX), static_cast<int16>(Y + BarTop), static_cast<int16>(static_cast<int32>(Deathblow.Percent) * BarLength / 100), BarHeight});
				continue;
			}
			if (Deathblow.ApCost != 0)
			{
				Type(Codes(std::to_string(Deathblow.ApCost) + " AP"), Row, true, CostX, Y);
			}
			for (std::size_t Press = 0; Press < Deathblow.Presses.size(); ++Press)
			{
				AddButton(Deathblow.Presses[Press], PressesX + static_cast<int32>(Press) * PressStep, Y);
			}
		}
		if (!bAny)
		{
			FTyped& Nothing = Type(Codes(OptionsText::DeathblowList::Empty), 0, false, MiddleX, EmptyY);
			Nothing.X -= Nothing.Width / 2;
		}
		for (const std::vector<FVramImage>* Strips : {&NameStrips, &NumberStrips})
		{
			for (const FVramImage& Strip : *Strips)
			{
				PictureVram.Upload(Strip);
			}
		}
	}

	void FDeathblowListScreen::AddButton(uint8 Press, int32 X, int32 Y)
	{
		for (int32 Frame = FirstRingButton; Frame <= LastRingButton; ++Frame)
		{
			const BattleHudButtons::FHudButton Button = BattleHudButtons::HudButton(Frame, bJapaneseCommands);
			const std::span<const FMenuSpritePart> Parts = Sheet.Frame(Frame);
			if (Button.Role != RoleOfPress(Press) || Parts.empty())
			{
				continue;
			}
			// The ring's frames are placed about their middle: the picture's own corner goes to the place asked for.
			const std::size_t First = ButtonPictures.size();
			Sheet.Draw(Frame, X - Parts.back().X, Y - Parts.back().Y, FullScale, ButtonPictures);
			for (std::size_t Part = First; Part < ButtonPictures.size(); ++Part)
			{
				ButtonPictures[Part].ButtonRole = Part + 1 == ButtonPictures.size() ? Button.Role : 0;
				ButtonPictures[Part].ButtonSlot = Button.Slot;
			}
			return;
		}
	}

	void FDeathblowListScreen::Build(FDrawList& Out, std::vector<FTextButtonCell>& Cells) const
	{
		Out.Primitives.clear();
		Cells.clear();
		// The whole display darkened twice as a window darkens what lies behind it, as under the message log.
		const FDrawColor Colour{WindowColour[0], WindowColour[1], WindowColour[2]};
		FDrawPrimitive Dark = MakeGouraudRect({0, 0, 320, 224}, {Colour, Colour, Colour, Colour});
		Dark.Blend = EDrawBlend::SemiTransparent;
		Dark.UntexturedBlend = EBlendMode::Subtract;
		Dark.bSpansDisplay = true;
		Dark.Clip = WholeDisplay;
		Out.Primitives.push_back(Dark);
		Out.Primitives.push_back(Dark);
		for (const FScreenRect& Bar : Bars)
		{
			Out.Primitives.push_back(MakeGouraudRect(Bar, {BarGreen, BarGreen, Black, Black}));
		}
		const std::size_t FirstLine = Out.Primitives.size();
		for (const FTyped& Line : Lines)
		{
			const FTexturePage Page{Line.bNumbers ? PageUnits : 0, 0, ETextureDepth::Indexed4, EBlendMode::Average};
			const FClutPosition Clut{(Line.Line & 1) != 0 ? OddClutX : 0, ClutY};
			FDrawPrimitive Sprite = MakeSprite(Line.X, Line.Y, Line.Width, StripRows, {0, Page, Clut}, 0, static_cast<uint8>(Line.Line / 2 * StripRows));
			Sprite.bModulate = false;
			Out.Primitives.push_back(Sprite);
		}
		for (const auto& [Line, Button] : Hints)
		{
			FTextButtonCell Cell;
			Cell.Primitive = static_cast<uint32>(FirstLine + Line);
			Cell.Width = static_cast<int16>(Lines[Line].Width);
			Cell.Button = Button;
			Cells.push_back(Cell);
		}
	}
}
