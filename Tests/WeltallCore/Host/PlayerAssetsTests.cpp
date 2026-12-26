#include "Foundation/AssetKey.h"
#include "Game/PlayerSettings.h"
#include "Graphics/Png.h"
#include "Graphics/TextureSheet.h"
#include "Host/GameContent.h"
#include "Host/GameDiscs.h"
#include "Host/PlayerAssets.h"
#include "Host/SettingsKeeper.h"
#include "Support/GameDiscs.h"
#include "Support/TestFolder.h"
#include "Text/MessageOverrides.h"
#include "Textures/TextureModLibrary.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <chrono>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

using namespace Weltall;

namespace
{
	/** A player's folder and what reads its assets. */
	struct FPlayer
	{
		explicit FPlayer(const char* Name, bool bExternalAssets) : Folder(Name), Content(Folder.Path / "Content")
		{
			FPlayerSettings Settings;
			Settings.bExternalAssets = bExternalAssets;
			Folder.Put("Settings.txt", WritePlayerSettings(Settings));
		}

		FReportLine Report()
		{
			return [this](EReport Kind, const std::string& Line)
			{
				const std::lock_guard Lock(Guard);
				if (Kind >= EReport::Warning)
				{
					Problems.push_back(Line);
				}
			};
		}

		Testing::FTestFolder Folder;
		std::mutex Guard;
		std::vector<std::string> Problems;
		FContentFolder Content;
	};

	/** Goes on with the export until Done says so, ten minutes at most: beside the whole suite it takes many times its own. */
	template <typename FDone>
	bool TickUntil(FPlayerAssets& Assets, const FDone& Done)
	{
		const auto Until = std::chrono::steady_clock::now() + std::chrono::minutes(10);
		while (!Done())
		{
			if (std::chrono::steady_clock::now() > Until)
			{
				return false;
			}
			Assets.Tick();
			std::this_thread::sleep_for(std::chrono::milliseconds(1));
		}
		return true;
	}
}

TEST_CASE("The player's assets are in use as the settings say, whatever the case of their folders", "[Host]")
{
	FPlayer Player("WeltallPlayerAssets", true);
	constexpr uint64 Key = 0xABCDEF;
	const std::vector<uint8> Png = WritePng(std::vector<uint8>(4 * 4 * 4, 255), 4, 4);
	Player.Folder.Put("assets/Textures/door-" + AssetKeyName(Key) + ".png", std::string(Png.begin(), Png.end()));
	FGameDiscs Discs(Player.Folder.Path / "Games", Player.Folder.Path, "", Player.Report());
	FSettingsKeeper Settings(Player.Folder.Path / "Settings.txt", Player.Report());
	FTextureModLibrary Textures(Player.Report(), {});
	FPlayerAssets Assets(Discs, Settings, Player.Content, Textures, Player.Report());
	CHECK(Textures.IsReplacing());
	CHECK(Textures.Find(Key, 4, 4, 1024).bPending);

	FPlayerSettings Changed = Settings.Settings();
	Changed.bExternalAssets = false;
	Changed.bCaptureTextures = true;
	Settings.Change(Changed);
	Assets.FollowSettings();
	CHECK_FALSE(Textures.IsReplacing());
	CHECK(Textures.IsCapturing());

	// Without a disc nothing can be exported.
	for (const EAssetExportKind Kind : {EAssetExportKind::Textures, EAssetExportKind::Music, EAssetExportKind::Text, EAssetExportKind::Dump, EAssetExportKind::Disc2})
	{
		CHECK_FALSE(Assets.StartExport(Kind));
		CHECK(Assets.Progress().State == EAssetExportState::Unavailable);
		CHECK(Assets.Progress().Kind == Kind);
		CHECK_FALSE(Assets.IsExporting());
	}
	CHECK(Player.Problems == std::vector<std::string>{});
}

TEST_CASE("A texture export saves each picture once, goes on where it stopped, and gives the disc the player's messages meanwhile", "[Host][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FPlayer Player("WeltallTextureExport", true);
	Player.Folder.Put("Games/disc.cue", Testing::SheetOfDisc(EDiscRelease::UsaDisc1));
	Player.Folder.Put("Assets/text/mine.txt", "message field/19/0\n{\nHello.\n}\n");
	FGameDiscs Discs(Player.Folder.Path / "Games", Player.Folder.Path, "", Player.Report());
	FSettingsKeeper Settings(Player.Folder.Path / "Settings.txt", Player.Report());
	FTextureModLibrary Textures(Player.Report(), {});
	FPlayerAssets Assets(Discs, Settings, Player.Content, Textures, Player.Report());
	REQUIRE(Discs.StartDisc() != nullptr);
	const std::shared_ptr<FDiscAssetStore>& Store = Discs.StartDisc()->Image().GetAssetStore();
	REQUIRE(Store);
	REQUIRE(Store->Messages());
	CHECK(Store->Messages()->Count() == 1);

	REQUIRE(Assets.StartExport(EAssetExportKind::Textures));
	CHECK_FALSE(Assets.StartExport(EAssetExportKind::Text));
	// Every streamed sprite file, map and file of pictures is an item.
	CHECK(Assets.Progress().Total > 33 + 121 + 730);
	REQUIRE(TickUntil(Assets, [&Assets]() { return Assets.Progress().Completed >= 2; }));
	CHECK(Assets.Progress().State == EAssetExportState::Running);
	Assets.CancelExport();
	CHECK(Assets.Progress().State == EAssetExportState::Cancelled);
	REQUIRE(TickUntil(Assets, [&Assets]() { return !Assets.IsExporting(); }));

	// Fei's cells are on one sheet for his one palette set, its layout beside it.
	const std::filesystem::path Fei = std::filesystem::path("Assets") / "textures" / "original" / "sprites" / "04-0005";
	const auto Layout = ReadTextureSheetLayout(Player.Folder.Read(Fei / "cells-0.tsv"));
	REQUIRE(Layout);
	CHECK(Layout->Cells.size() > 100);
	int32 Pngs = 0;
	for (const auto& Entry : std::filesystem::directory_iterator(Player.Folder.Path / Fei))
	{
		Pngs += Entry.path().extension() == ".png" ? 1 : 0;
	}
	CHECK(Pngs == 1);
	// The index waits for the whole export.
	CHECK(Player.Folder.Read("Assets/textures/original/index.tsv") == "(none)");

	// An edit saved over an original survives the export run again.
	Player.Folder.Put(Fei / "cells-0.png", "edited");
	REQUIRE(Assets.StartExport(EAssetExportKind::Textures));
	REQUIRE(TickUntil(Assets, [&Assets]() { return Assets.Progress().Completed >= 1; }));
	Assets.CancelExport();
	REQUIRE(TickUntil(Assets, [&Assets]() { return !Assets.IsExporting(); }));
	CHECK(Player.Folder.Read(Fei / "cells-0.png") == "edited");
	CHECK(Player.Problems == std::vector<std::string>{});
}

TEST_CASE("The Japanese version has text and a font of its own, and nothing to expand its Disc 2 with", "[Host][Content]")
{
	REQUIRE_DISC(Usa, EDiscRelease::UsaDisc1);
	REQUIRE_DISC(Japan, EDiscRelease::JapanDisc1);
	FPlayer Player("WeltallJapaneseAssets", true);
	Player.Folder.Put("Games/usa.cue", Testing::SheetOfDisc(EDiscRelease::UsaDisc1));
	Player.Folder.Put("Games/japan.cue", Testing::SheetOfDisc(EDiscRelease::JapanDisc1));
	Player.Folder.Put("Assets/text/mine.txt", "message field/19/0\n{\nHello.\n}\nmessage field/19/1\n{\nHello.\n}\n");
	Player.Folder.Put("Assets/Japan/text/mine.txt", "message field/19/0\n{\n\u3053\u3093\u306B\u3061\u306F\n}\n");
	FGameDiscs Discs(Player.Folder.Path / "Games", Player.Folder.Path, "", Player.Report(), EDiscLanguage::Japanese);
	FSettingsKeeper Settings(Player.Folder.Path / "Settings.txt", Player.Report());
	FTextureModLibrary Textures(Player.Report(), {});
	FPlayerAssets Assets(Discs, Settings, Player.Content, Textures, Player.Report());
	CHECK(Discs.Library().Find(EDiscRelease::UsaDisc1)->Image().GetAssetStore()->Messages()->Count() == 2);
	CHECK(Discs.Library().Find(EDiscRelease::JapanDisc1)->Image().GetAssetStore()->Messages()->Count() == 1);
	for (const EAssetExportKind Kind : {EAssetExportKind::Disc2, EAssetExportKind::Shareable})
	{
		CHECK_FALSE(Assets.StartExport(Kind));
		CHECK(Assets.Progress().State == EAssetExportState::Unavailable);
		CHECK(Assets.Progress().Kind == Kind);
	}
	REQUIRE(Assets.StartExport(EAssetExportKind::Text));
	REQUIRE(TickUntil(Assets, [&Assets]() { return !Assets.IsExporting(); }));
	CHECK(Assets.Progress().State == EAssetExportState::Complete);
	const std::string Font = Player.Folder.Read("Assets/Japan/font/original/font.png");
	CHECK(IsPng(std::span(reinterpret_cast<const uint8*>(Font.data()), Font.size())));
	CHECK_FALSE(std::filesystem::exists(Player.Folder.Path / "Assets" / "font"));
	CHECK(Player.Problems == std::vector<std::string>{});
}

TEST_CASE("The text export ends with the font's sheet, and a dump copies the disc's files", "[Host][Content]")
{
	REQUIRE_DISC(Disc, EDiscRelease::UsaDisc1);
	FPlayer Player("WeltallTextExportWhole", false);
	Player.Folder.Put("Games/disc.cue", Testing::SheetOfDisc(EDiscRelease::UsaDisc1));
	FGameDiscs Discs(Player.Folder.Path / "Games", Player.Folder.Path, "", Player.Report());
	FSettingsKeeper Settings(Player.Folder.Path / "Settings.txt", Player.Report());
	FTextureModLibrary Textures(Player.Report(), {});
	FPlayerAssets Assets(Discs, Settings, Player.Content, Textures, Player.Report());
	REQUIRE(Assets.StartExport(EAssetExportKind::Text));
	REQUIRE(TickUntil(Assets, [&Assets]() { return !Assets.IsExporting(); }));
	CHECK(Assets.Progress().State == EAssetExportState::Complete);
	CHECK(Assets.Progress().Completed == Assets.Progress().Total);
	const std::string Font = Player.Folder.Read("Assets/font/original/font.png");
	CHECK(IsPng(std::span(reinterpret_cast<const uint8*>(Font.data()), Font.size())));

	REQUIRE(Assets.StartExport(EAssetExportKind::Dump));
	REQUIRE(TickUntil(Assets, [&Assets]() { return Assets.Progress().Completed > 1 << 20; }));
	Assets.CancelExport();
	CHECK(Assets.Progress().State == EAssetExportState::Cancelled);
	CHECK_FALSE(Assets.IsExporting());
	CHECK(Player.Problems == std::vector<std::string>{});
}
