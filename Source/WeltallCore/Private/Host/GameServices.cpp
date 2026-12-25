#include "Host/GameServices.h"

#include "Achievements/Achievements.h"
#include "Host/GameDiscs.h"
#include "Host/PlayerMods.h"
#include "Host/SettingsKeeper.h"
#include "Menu/MenuGameMenus.h"

#include <utility>

namespace Weltall
{
	void GiveServices(FGameRun& Run, FGameServices Services)
	{
		FSettingsKeeper* Settings = Services.Settings;
		FGameDiscs* Discs = Services.Discs;
		Settings->SetJapaneseCommands(Run.Identity().bJapaneseCommands);
		const FPlayerMods* Mods = Services.Mods;
		Run.SetButtonGlyphs(Services.Glyphs);
		Run.SetSaves(Services.Saves);
		Run.SetSaveStates(Services.States);
		Run.SetDeviceFiles(Services.DeviceFiles);
		Run.SetAchievements(Services.Achievements);
		Run.SetPerfectWorksSubtitles(Mods->PerfectWorksSubtitles(), Mods->UsesPerfectWorks());
		Run.SetLanguages({Discs->Library().Languages(), Discs->Library().PlayedLanguage(), Mods->UsesItalian() ? EDiscLanguage::Italian : EDiscLanguage::Automatic});
		Run.SetCameraMoved([Settings](const FFieldCameraOffsets& Field, const FWorldMapCameraOffsets& WorldMap) { Settings->KeepCameraOffsets(Field, WorldMap); });
		Run.SetBattleSpeedStepped([Settings](EBattleSpeed Speed) { Settings->KeepBattleSpeed(Speed); });
		Run.SetDiscSought([Discs, Mods, LookedFor = std::move(Services.DiscsLookedFor)](EDiscRelease Release)
		{
			Discs->Rescan();
			if (LookedFor)
			{
				LookedFor();
			}
			Mods->GiveTo(Discs->Library());
			return Discs->Library().Find(Release);
		});
		Run.SetStopped(std::move(Services.Stopped));

		FMenuGameMenus& Menus = Run.Menus();
		Menus.SetKeys(Services.Keys);
		Menus.SetAssets(Services.Assets);
		Menus.SetDiscFolder(Services.DiscFolder);
		Menus.SetUpdates(Services.Updates);
		Menus.SetAchievements(Services.Achievements, Services.Typing);
		Menus.SetMods([Mods]() { return Mods->MenuMods(); });
		Menus.SetDisplayModes(std::move(Services.DisplayModes));
		Menus.SetSettingsFollowed([Settings](const FPlayerSettings& Changed) { Settings->Follow(Changed); });
		Menus.SetSettingsKept([Settings](const FPlayerSettings& Kept) { Settings->Change(Kept); });
		Menus.SetQuit(std::move(Services.Quit));
	}
}
