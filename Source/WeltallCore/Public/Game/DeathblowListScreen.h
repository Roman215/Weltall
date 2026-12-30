#pragma once

#include "Battle/BattleDeathblowList.h"
#include "Foundation/Types.h"
#include "Graphics/Vram.h"
#include "Input/ButtonGlyphs.h"
#include "Input/PadState.h"
#include "Menu/MenuPrimitive.h"
#include "Presentation/DrawList.h"
#include "Text/MesWindow.h"

#include <array>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

namespace Weltall
{
	class FMenuSpriteSheet;

	/**
	 * The Deathblows open over a battle (the port's own screen): a member's list with the rows the menu's Skills screen has,
	 * in the game's message font over the picture darkened as the game's windows darken it. A learned one shows its AP and
	 * the buttons that perform it, one at least half learned its percentage and bar. L1 and R1 or Left and Right show the
	 * other members' lists; Confirm or Cancel closes it. The battle stands still while it is open.
	 */
	class FDeathblowListScreen
	{
	public:
		/** The rows' height and the first one's top on the 320 x 224 screen. */
		static constexpr int32 RowHeight = 14;
		static constexpr int32 FirstRowY = 32;
		/** The buttons' columns: the first one's left edge and the step to the next. */
		static constexpr int32 PressesX = 204;
		static constexpr int32 PressStep = 16;
		/** The learning bar's length when the Deathblow is learned whole. */
		static constexpr int32 BarLength = 54;

		/**
		 * Opened at the list of Members' ShownSlot (the first of them where none has it), its text typed as Text has it, read
		 * by the kernel's two palettes for even and odd lines (TextClut, 16 colours each), over the picture less WindowColour;
		 * the buttons are the battle's own pictures of them in Sheet, which must outlive it with what Text names.
		 * bJapaneseCommands: the game reads its attack buttons as the Japanese release does (FKernelPad::HasJapaneseCommands).
		 */
		WELTALLCORE_API FDeathblowListScreen(std::vector<FMemberDeathblows> Members, uint8 ShownSlot, const FMesContext& Text,
			std::span<const uint16, 32> TextClut, std::array<uint8, 3> WindowColour, bool bJapaneseCommands,
			const FMenuSpriteSheet& Sheet);

		/** A display frame with Held down (the buttons held as it opened count only once let go); false once the player has closed it. */
		WELTALLCORE_API bool Update(FPadState Held);

		/** The party slot whose list is shown. */
		uint8 ShownSlot() const { return Members[Shown].Slot; }

		/** The darkened picture, the text and the bars over the 320 x 224 game screen in Out, the buttons its text names in Cells; its textures are Pictures(). */
		WELTALLCORE_API void Build(FDrawList& Out, std::vector<FTextButtonCell>& Cells) const;

		const FVram& Pictures() const { return PictureVram; }

		/** The attack buttons' pictures, over the rest, their textures the battle's own VRAM. */
		std::span<const FMenuPrimitive> Buttons() const { return ButtonPictures; }

	private:
		/** A line of text as it was typed: where it stands, its width, and where it lies in the pictures. */
		struct FTyped
		{
			int32 X = 0;
			int32 Y = 0;
			int32 Width = 0;
			int32 Line = 0;
			bool bNumbers = false;
		};

		/** The shown member's list typed, and its bars and buttons laid out. */
		void ShowMember();
		/** The picture of the button of an attack (FListedDeathblow::Presses) with its top left corner at (X, Y). */
		void AddButton(uint8 Press, int32 X, int32 Y);
		/** String typed into the pictures' line Line, among the numbers beside the names where bNumbers says so. */
		FTyped& Type(std::span<const uint8> String, int32 Line, bool bNumbers, int32 X, int32 Y);
		/** Plain text in the font's codes. */
		std::vector<uint8> Codes(std::string_view Plain) const;

		std::vector<FMemberDeathblows> Members;
		std::size_t Shown = 0;
		FMesContext Text;
		std::array<uint8, 3> WindowColour;
		bool bJapaneseCommands = false;
		const FMenuSpriteSheet& Sheet;
		uint16 Previous = 0;
		bool bFirstFrame = true;
		FMesWindow NameTyping;
		FMesWindow NumberTyping;
		/** The lines typed two to a strip, the names and the numbers beside them. */
		std::vector<FVramImage> NameStrips;
		std::vector<FVramImage> NumberStrips;
		std::vector<FTyped> Lines;
		std::vector<FScreenRect> Bars;
		/** The two lines naming L1 and R1, by their places in Lines; none where one member alone has a list. */
		std::vector<std::pair<std::size_t, EPadButton>> Hints;
		FVram PictureVram;
		std::vector<FMenuPrimitive> ButtonPictures;
	};
}
