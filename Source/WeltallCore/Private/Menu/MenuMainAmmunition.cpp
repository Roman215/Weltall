#include "Menu/MenuMain.h"

namespace Weltall
{
	void FMenuMain::DrawEquippedAmmunition(int32 Slot, int32 Page, bool bGear, bool bSaved)
	{
		EquipList.AmmunitionDigits.clear();
		if (Page == 0 || !Services.Options.bAmmunitionKept)
		{
			return;
		}
		const FMenuMainTables& Tables = Resources.Main();
		for (const std::size_t Gun : {std::size_t{0}, std::size_t{3}})
		{
			const uint8 Loaded = bSaved ? EquipList.SavedSlots[5 + Gun] : RecordByte(Slot, bGear, (bGear ? 0x04 : 0x6F) + Gun);
			if (Loaded == 0)
			{
				continue;
			}
			std::vector<FMenuPrimitive> Digits;
			DrawDigits(Digits, AmmunitionCount(bGear, Loaded), 6, 3, 108, Tables.SlotLabelY[2 + Gun], false);
			SetLayerSprites(Digits);
			EquipList.AmmunitionDigits.insert(EquipList.AmmunitionDigits.end(), Digits.begin(), Digits.end());
		}
	}
}
