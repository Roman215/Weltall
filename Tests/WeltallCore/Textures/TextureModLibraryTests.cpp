#include "Foundation/AssetKey.h"
#include "Foundation/Crc32.h"
#include "Graphics/BeetleTextureNames.h"
#include "Graphics/Png.h"
#include "Graphics/SpriteFramePictures.h"
#include "Graphics/TextureRegion.h"
#include "Graphics/TextureSheet.h"
#include "Support/TestFolder.h"
#include "Support/ZipWriter.h"
#include "Textures/TextureModLibrary.h"

#include <catch_amalgamated.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

using namespace Weltall;
using namespace Weltall::Testing;

namespace
{
	constexpr int64 MostPixels = 1 << 20;
	const std::string Originals(TextureOriginalsFolder);

	using FColor = std::array<uint8, 4>;
	constexpr FColor White{255, 255, 255, 255};

	std::string TextOf(const std::vector<uint8>& Bytes)
	{
		return {Bytes.begin(), Bytes.end()};
	}

	std::vector<uint8> SolidPng(int32 Width, int32 Height, const FColor& Color = White)
	{
		std::vector<uint8> Rgba;
		for (int32 Pixel = 0; Pixel < Width * Height; ++Pixel)
		{
			Rgba.insert(Rgba.end(), Color.begin(), Color.end());
		}
		return WritePng(Rgba, Width, Height);
	}

	/** A PNG of clear pixels but the red of one of its top row. */
	std::vector<uint8> MarkedPng(int32 Width, int32 Height, int32 MarkedColumn, uint8 Red)
	{
		std::vector<uint8> Rgba(static_cast<std::size_t>(Width * Height * 4));
		Rgba[static_cast<std::size_t>(MarkedColumn) * 4] = Red;
		return WritePng(Rgba, Width, Height);
	}

	FImageRgba8 Picture(int32 Width, int32 Height)
	{
		return {Width, Height, std::vector<uint8>(static_cast<std::size_t>(Width * Height * 4), 200)};
	}

	std::string PngName(uint64 Key)
	{
		return AssetKeyName(Key) + ".png";
	}

	std::string PackName(const std::vector<uint16>& Upload, const std::vector<uint16>& Palette)
	{
		return BeetleTextureFileName({Crc32OfUnits(Upload), Crc32OfUnits(Palette)});
	}

	/** A library of a fresh folder's, and what it warned of. */
	struct FLibrary
	{
		explicit FLibrary(const char* Name) : Folder(Name) {}

		void Configure(bool bReplacements, bool bCapture, uint8 Kinds = 0xFF, std::vector<std::string> Off = {})
		{
			Library.Configure({Folder.Path, bReplacements, bCapture, Kinds, std::move(Off)});
		}
		/** Finds the folder's pictures again. */
		void Refresh()
		{
			Configure(false, false);
			Configure(true, false);
		}
		/** Key's lookup once its reading, if one starts, has arrived. */
		FTextureModLookup Read(uint64 Key, int32 Width, int32 Height, int64 MaxPixels = MostPixels)
		{
			const FTextureModLookup Lookup = Library.Find(Key, Width, Height, MaxPixels);
			if (!Lookup.bPending)
			{
				return Lookup;
			}
			Library.FinishDecodes();
			return Library.Find(Key, Width, Height, MaxPixels);
		}
		int32 WarningsOf(std::string_view Text)
		{
			const std::lock_guard Lock(Guard);
			return static_cast<int32>(std::ranges::count_if(Warnings, [Text](const std::string& Line) { return Line.find(Text) != std::string::npos; }));
		}

		FTestFolder Folder;
		std::mutex Guard;
		std::vector<std::string> Warnings;
		FTextureModLibrary Library{[this](EReport Kind, const std::string& Line)
		{
			if (Kind >= EReport::Warning)
			{
				const std::lock_guard Lock(Guard);
				Warnings.push_back(Line);
			}
		}, {}};
	};
}

TEST_CASE("Textures are captured and replaced by pictures of their key, at any size up to 16 times theirs", "[textures]")
{
	FLibrary Mods("WeltallTextureModLibrary");
	FTextureModLibrary& Library = Mods.Library;
	constexpr uint64 Key = 0x0123456789ABCDEFull;
	const std::string Captured = Originals + "/captured/";
	Mods.Configure(false, true);
	CHECK(Library.NeedsCapture(Key));
	Library.Capture(Key, Picture(4, 2));
	CHECK_FALSE(Library.NeedsCapture(Key));
	CHECK(Mods.Read(Key, 4, 2).Image == nullptr);
	Library.WaitForCaptures();
	const std::string Saved = Mods.Folder.Read(Captured + PngName(Key));
	const auto Written = ReadPng(std::span(reinterpret_cast<const uint8*>(Saved.data()), Saved.size()), MostPixels);
	REQUIRE(Written);
	CHECK(Written->Pixels == Picture(4, 2).Pixels);

	// An edited copy may sit anywhere outside the originals, with a description before its key.
	Mods.Folder.Put("village/door-" + PngName(Key), TextOf(SolidPng(8, 4)));
	const uint64 Stretched = Key + 1;
	Mods.Folder.Put(PngName(Stretched), TextOf(SolidPng(6, 5)));
	const uint64 TooLarge = Key + 4;
	Mods.Folder.Put(PngName(TooLarge), TextOf(SolidPng(65, 2)));
	const uint64 OriginalOnly = Key + 2;
	Mods.Folder.Put(Originals + "/field/" + PngName(OriginalOnly), TextOf(SolidPng(4, 2)));
	// Hidden files and folders are left out: macOS's companion of a copied file ("._" and its name, an AppleDouble
	// header and no picture) sorts before the picture it stands beside.
	std::string Companion(4096, '\0');
	Companion[1] = 5;
	Companion[2] = 0x16;
	Companion[3] = 7;
	Companion[5] = 2;
	Mods.Folder.Put("village/._door-" + PngName(Key), Companion);
	const uint64 Hidden = Key + 3;
	Mods.Folder.Put(".backup/" + PngName(Hidden), TextOf(SolidPng(4, 2)));
	Mods.Configure(true, false);
	CHECK(Library.Find(Key, 4, 2, MostPixels).bPending);
	CHECK(Library.Find(Key, 4, 2, MostPixels).bPending);
	const auto Replacement = Mods.Read(Key, 4, 2).Image;
	REQUIRE(Replacement);
	CHECK(Replacement->Width == 8);
	CHECK(Replacement->Height == 4);
	CHECK(Replacement->Rgba[2] == 255);
	const FTextureModLookup Again = Library.Find(Key, 4, 2, MostPixels);
	CHECK(Again.Image == Replacement);
	CHECK_FALSE(Again.bPending);
	const auto Other = Mods.Read(Stretched, 4, 2).Image;
	REQUIRE(Other);
	CHECK(Other->Width == 6);
	CHECK(Other->Height == 5);
	CHECK(Mods.Warnings.empty());
	CHECK(Mods.Read(TooLarge, 4, 2).Image == nullptr);
	CHECK(Mods.WarningsOf("at most 16 times 4 x 2") == 1);
	CHECK_FALSE(Library.Find(TooLarge, 4, 2, MostPixels).bPending);
	CHECK(Mods.Read(OriginalOnly, 4, 2).Image == nullptr);
	CHECK(Mods.Read(Hidden, 4, 2).Image == nullptr);

	Mods.Configure(false, true);
	CHECK_FALSE(Library.NeedsCapture(OriginalOnly));
	Mods.Configure(false, false);
	CHECK_FALSE(Library.IsActive());
	CHECK(Mods.Read(Key, 4, 2).Image == nullptr);

	// A queued capture keeps its original folder across a change of settings.
	constexpr uint64 Queued = Key + 5;
	Mods.Configure(false, true);
	Library.Capture(Queued, Picture(2, 2));
	Library.Configure({Mods.Folder.Path / "other", false, false});
	Library.WaitForCaptures();
	CHECK(std::filesystem::exists(Mods.Folder.Path / (Captured + PngName(Queued))));
}

TEST_CASE("A texture sheet is read once for all its pictures, each cut at its edges' nearest pixels", "[textures]")
{
	FLibrary Mods("WeltallTextureModSheets");
	FTextureModLibrary& Library = Mods.Library;
	// A layout beside a PNG twice its size, its second picture a texel to the right of its first.
	const FTextureSheetLayout Layout{9, 4, {{0x5100, 0, 0, 4, 2}, {0x5200, 5, 0, 4, 4}}};
	Mods.Folder.Put("party/cells-0.png", TextOf(MarkedPng(18, 8, 10, 77)));
	Mods.Folder.Put("party/cells-0.tsv", WriteTextureSheetLayout(Layout));
	Mods.Configure(true, false);
	const uint64 Started = Library.DecodesStarted();
	CHECK(Library.Find(0x5200, 4, 4, MostPixels).bPending);
	CHECK(Library.Find(0x5100, 4, 2, MostPixels).bPending);
	CHECK(Library.DecodesStarted() - Started == 1);
	Library.FinishDecodes();
	const auto OnSheet = Library.Find(0x5200, 4, 4, MostPixels).Image;
	REQUIRE(OnSheet);
	CHECK(OnSheet->Width == 8);
	CHECK(OnSheet->Rgba[0] == 77);
	CHECK(Library.Find(0x5100, 4, 2, MostPixels).Image);

	// Sized otherwise by its layout than its region is, a picture is refused.
	Mods.Refresh();
	CHECK(Mods.Read(0x5100, 4, 4).Image == nullptr);
	CHECK(Mods.WarningsOf("holds key 0000000000005100 at 4 x 2, where it is drawn 4 x 4") == 1);

	// The same sheet at one and a half times its layout's height and fourteen ninths of its width.
	Mods.Folder.Put("party/cells-0.png", TextOf(MarkedPng(14, 6, 8, 99)));
	Mods.Refresh();
	const auto Cut = Mods.Read(0x5200, 4, 4).Image;
	const auto Beside = Library.Find(0x5100, 4, 2, MostPixels).Image;
	REQUIRE(Cut);
	REQUIRE(Beside);
	CHECK(Cut->Width == 6);
	CHECK(Cut->Height == 6);
	CHECK(Cut->Rgba[0] == 99);
	CHECK(Beside->Width == 6);
	CHECK(Beside->Height == 3);
}

TEST_CASE("Texture budgets keep the images renderers hold and defer decoding", "[textures]")
{
	FLibrary Mods("WeltallTextureModBudget");
	FTextureModLibrary& Library = Mods.Library;
	const std::string Small = TextOf(SolidPng(512, 512));
	const std::string Large = TextOf(SolidPng(4096, 4096));
	constexpr uint64 First = 0x1000;
	constexpr uint64 Deferred = 0x2000;
	Mods.Folder.Put(PngName(First), Small);
	Mods.Folder.Put(PngName(Deferred), Small);
	for (uint64 Number = 0; Number < 4; ++Number)
	{
		Mods.Folder.Put(PngName(0x3000 + Number), Large);
	}
	Mods.Configure(true, false);
	const auto Held = Mods.Read(First, 256, 256).Image;
	REQUIRE(Held);

	const FTextureModLookup OverBudget = Mods.Read(Deferred, 256, 256, 512 * 511);
	CHECK(OverBudget.Image == nullptr);
	CHECK(OverBudget.bOverBudget);
	// Its size is known now: the file is not read again while the budget is too small.
	Mods.Folder.Put(PngName(Deferred), "Not a PNG");
	const FTextureModLookup Again = Library.Find(Deferred, 256, 256, 512 * 511);
	CHECK(Again.Image == nullptr);
	CHECK_FALSE(Again.bPending);
	CHECK(Again.bOverBudget);
	Mods.Folder.Put(PngName(Deferred), Small);
	CHECK(Mods.Read(Deferred, 256, 256, 512 * 512).Image);

	// Asked for together, the large pictures are read side by side; together they fill the cache.
	for (uint64 Number = 0; Number < 4; ++Number)
	{
		Library.Find(0x3000 + Number, 256, 256, 4096 * 4096);
	}
	Library.FinishDecodes();
	for (uint64 Number = 0; Number < 4; ++Number)
	{
		CHECK(Library.Find(0x3000 + Number, 256, 256, 4096 * 4096).Image);
	}
	CHECK(Library.Find(First, 256, 256, MostPixels).Image == Held);
}

TEST_CASE("A capture follows no link out of the originals", "[textures]")
{
	FLibrary Mods("WeltallTextureModLinks");
	constexpr uint64 Key = 0x42;
	const std::filesystem::path Partial = Mods.Folder.Path / (Originals + "/captured/" + PngName(Key) + ".partial");
	const std::string Mod = "Existing mod contents must survive a capture.";
	Mods.Folder.Put("existing-mod.png", Mod);
	Mods.Folder.Put(Originals + "/captured/other.txt", "");
	std::error_code Error;
	std::filesystem::create_symlink(Mods.Folder.Path / "existing-mod.png", Partial, Error);
	if (Error)
	{
		WARN("Links cannot be made here");
		return;
	}
	Mods.Configure(false, true);
	Mods.Library.Capture(Key, Picture(2, 2));
	Mods.Library.WaitForCaptures();
	CHECK(Mods.Folder.Read("existing-mod.png") == Mod);
	CHECK_FALSE(std::filesystem::exists(Mods.Folder.Path / (Originals + "/captured/" + PngName(Key))));
}

TEST_CASE("A Beetle pack's pictures of the kinds the player hides are not read", "[textures]")
{
	FLibrary Mods("WeltallBeetlePackKinds");
	// A line of typed text: a 4-bit upload of 4 x 8 units through a palette of 16 colours, and a pack's picture of it.
	FVram Vram;
	FVramImage Line{{64, 0, 4, 8}, std::vector<uint16>(32, 0x1111)};
	Line.Kind = EVramUploadKind::Text;
	Vram.Upload(Line);
	const FVramImage Clut{{0, 480, 16, 1}, std::vector<uint16>(16, 0x03E0)};
	Vram.Upload(Clut);
	const FTextureRegion Region{PackTextureView({64, 0, ETextureDepth::Indexed4}, {0, 480}), 0, 0, 16, 8};
	Mods.Folder.Put("Xenogears-texture-replacements/" + PackName(Line.Units, Clut.Units) + ".png", TextOf(SolidPng(16, 8)));

	const uint64 Key = TextureRegionKey(Vram, Region);
	Mods.Configure(true, false, static_cast<uint8>(0xFF & ~(1u << static_cast<uint32>(EVramUploadKind::Text))));
	const FTextureModLookup Hidden = Mods.Library.FindPacked(Vram, Region, Key, MostPixels);
	CHECK_FALSE(Hidden.bPending);
	CHECK(Hidden.Image == nullptr);

	Mods.Configure(true, false);
	CHECK(Mods.Library.FindPacked(Vram, Region, Key, MostPixels).bPending);
	Mods.Library.FinishDecodes();
	CHECK(Mods.Library.FindPacked(Vram, Region, Key, MostPixels).Image);

	// The folder, which may hold hundreds of thousands of pictures, is not gone through again for another kind.
	const uint64 Late = Key + 1;
	Mods.Folder.Put(PngName(Late), TextOf(SolidPng(4, 2)));
	Mods.Configure(true, false, 0);
	CHECK_FALSE(Mods.Library.Find(Late, 4, 2, MostPixels).bPending);
	CHECK(Mods.Library.FindPacked(Vram, Region, Key, MostPixels).Image == nullptr);
	Mods.Refresh();
	CHECK(Mods.Library.Find(Late, 4, 2, MostPixels).bPending);
	Mods.Library.FinishDecodes();
}

TEST_CASE("A texture pack the player turned off is not read, the others and the loose pictures still are", "[textures]")
{
	FLibrary Mods("WeltallPacksOff");
	constexpr uint64 Shared = 0x1111222233334444ull;
	constexpr uint64 OwnOfSecond = Shared + 1;
	constexpr uint64 Loose = Shared + 2;
	// Two packs picture the same texture: the first by path wins while both are on.
	Mods.Folder.Put("A pack/" + PngName(Shared), TextOf(SolidPng(4, 2, {255, 0, 0, 255})));
	Mods.Folder.Put("B pack/" + PngName(Shared), TextOf(SolidPng(4, 2, {0, 0, 255, 255})));
	Mods.Folder.Put("B pack/more/" + PngName(OwnOfSecond), TextOf(SolidPng(4, 2)));
	Mods.Folder.Put(PngName(Loose), TextOf(SolidPng(4, 2)));

	Mods.Configure(true, false);
	const FTextureModLookup BothOn = Mods.Read(Shared, 4, 2);
	REQUIRE(BothOn.Image);
	CHECK(BothOn.Image->Rgba[0] == 255);

	// Turning the first off shows the second's picture, without moving any file; the name's case does not matter.
	Mods.Configure(true, false, 0xFF, {"a PACK"});
	const FTextureModLookup FirstOff = Mods.Read(Shared, 4, 2);
	REQUIRE(FirstOff.Image);
	CHECK(FirstOff.Image->Rgba[2] == 255);
	CHECK(Mods.Read(Loose, 4, 2).Image);

	// Both off: their pictures are gone, the loose one at the top stays.
	Mods.Configure(true, false, 0xFF, {"A pack", "B pack"});
	CHECK(Mods.Read(Shared, 4, 2).Image == nullptr);
	CHECK(Mods.Read(OwnOfSecond, 4, 2).Image == nullptr);
	CHECK(Mods.Read(Loose, 4, 2).Image);

	// Back on: as before.
	Mods.Configure(true, false);
	CHECK(Mods.Read(OwnOfSecond, 4, 2).Image);
}

TEST_CASE("Zipped texture packs are read in place", "[textures]")
{
	FLibrary Mods("WeltallTextureArchives");
	// Pictures of 16 x 4 texels in one 4-bit page, each one index throughout, through one palette.
	FVram Vram;
	const FVramImage Clut{{0, 480, 16, 1}, std::vector<uint16>(16, 0x001F)};
	Vram.Upload(Clut);
	const uint32 View = PackTextureView({64, 0, ETextureDepth::Indexed4}, {0, 480});
	std::vector<FTextureRegion> Regions;
	std::vector<std::vector<uint16>> Units;
	for (uint8 Number = 0; Number < 5; ++Number)
	{
		Units.push_back(std::vector<uint16>(16, static_cast<uint16>(0x1111 * (Number + 1))));
		Vram.Upload({{64, static_cast<int16>(Number * 4), 4, 4}, Units.back()});
		Regions.push_back({View, 0, static_cast<uint8>(Number * 4), 16, 4});
	}
	const auto NameOfKey = [&](std::size_t Number) { return AssetKeyName(TextureRegionKey(Vram, Regions[Number])); };
	// An HD pack's own kind of picture: 16 x 4 as four BC7 blocks, each pixel grey and opaque (mode 5, both endpoints alike).
	std::vector<uint8> Bc7;
	for (const uint32 Value : {0x37434258u, 1u, 16u, 4u, 1u, 0u, 64u, 0u})
	{
		for (int32 Byte = 0; Byte < 4; ++Byte)
		{
			Bc7.push_back(static_cast<uint8>(Value >> (8 * Byte)));
		}
	}
	uint64 Block = 1ull << 5;
	for (int32 At = 8; At < 50; At += 7)
	{
		Block |= 64ull << At;
	}
	for (int32 Byte = 0; Byte < 4 * 16; ++Byte)
	{
		Bc7.push_back(Byte % 16 < 8 ? static_cast<uint8>(Block >> (8 * (Byte % 16))) : uint8{0});
	}
	constexpr FColor Blue{0, 0, 255, 255};
	constexpr FColor Green{0, 255, 0, 255};
	constexpr FColor Yellow{255, 255, 0, 255};
	constexpr FColor Red{255, 0, 0, 255};
	const std::string Layout = "sheet\t16\t4\n" + NameOfKey(3) + "\t0\t0\t16\t4\n";
	Mods.Folder.Put("Some pack.ZIP", TextOf(MakeZip({
		{"pack/" + PackName(Units[0], Clut.Units) + ".png", SolidPng(32, 8, Blue)},
		{"pack/" + PackName(Units[1], Clut.Units) + ".bc7", Bc7},
		{"own/wall-" + NameOfKey(2) + ".png", SolidPng(32, 8, Green)},
		{"sheets/walls.png", SolidPng(32, 8, Yellow)},
		{"sheets/walls.tsv", {Layout.begin(), Layout.end()}},
		// What macOS keeps beside a file, and the originals of a folder zipped whole: neither is a replacement.
		{"__MACOSX/pack/" + PackName(Units[4], Clut.Units) + ".png", SolidPng(32, 8)},
		{Originals + "/wall-" + NameOfKey(4) + ".png", SolidPng(32, 8)},
	})));
	Mods.Configure(true, false);
	const auto Read = [&](std::size_t Number) -> std::shared_ptr<const FTextureModImage>
	{
		const uint64 Key = TextureRegionKey(Vram, Regions[Number]);
		const auto Ask = [&]()
		{
			const FTextureModLookup Own = Mods.Library.Find(Key, 16, 4, MostPixels);
			return Own.Image || Own.bPending ? Own : Mods.Library.FindPacked(Vram, Regions[Number], Key, MostPixels);
		};
		Ask();
		Mods.Library.FinishDecodes();
		return Ask().Image;
	};
	const auto ColorOf = [&Read](std::size_t Number)
	{
		const auto Image = Read(Number);
		return Image ? FColor{Image->Rgba[0], Image->Rgba[1], Image->Rgba[2], 255} : FColor{};
	};
	CHECK(ColorOf(0) == Blue);
	CHECK(ColorOf(1) == FColor{129, 129, 129, 255});
	CHECK(ColorOf(2) == Green);
	CHECK(ColorOf(3) == Yellow);
	CHECK(Read(4) == nullptr);
	CHECK(Mods.Warnings.empty());

	// A pack unpacked beside it, nearer the folder's top, comes first; a broken archive is passed over.
	Mods.Folder.Put(PackName(Units[0], Clut.Units) + ".png", TextOf(SolidPng(32, 8, Red)));
	Mods.Folder.Put("broken.zip", "not an archive");
	Mods.Refresh();
	CHECK(Mods.WarningsOf("Cannot read texture pack") == 1);
	CHECK(ColorOf(0) == Red);
}

TEST_CASE("A texture pack's zip kept outside the textures folder is read through its link", "[textures]")
{
	FLibrary Mods("WeltallTextureLinks");
	FVram Vram;
	const FVramImage Clut{{0, 480, 16, 1}, std::vector<uint16>(16, 0x001F)};
	Vram.Upload(Clut);
	Vram.Upload({{64, 0, 4, 4}, std::vector<uint16>(16, 0x1111)});
	const FTextureRegion Region{PackTextureView({64, 0, ETextureDepth::Indexed4}, {0, 480}), 0, 0, 16, 4};
	const uint64 Key = TextureRegionKey(Vram, Region);
	const std::vector<uint8> Zip = MakeZip({{"pack/wall-" + AssetKeyName(Key) + ".png", SolidPng(32, 8, FColor{0, 255, 0, 255})}});
	const auto Shows = [&]()
	{
		Mods.Library.Find(Key, 16, 4, MostPixels);
		Mods.Library.FinishDecodes();
		return Mods.Library.Find(Key, 16, 4, MostPixels).Image != nullptr;
	};
	Mods.Folder.Put("Walls.zip.link", "content://downloads/7\n" + std::to_string(Zip.size()) + "\n");

	// Nothing here opens one: a folder copied from another device.
	Mods.Configure(true, false);
	CHECK_FALSE(Shows());
	CHECK(Mods.WarningsOf("Cannot read texture pack") == 1);

	std::vector<std::string> Asked;
	Mods.Library.SetLinkedPacks([&](const std::string& Address) -> TResult<std::unique_ptr<IByteSource>>
	{
		Asked.push_back(Address);
		return std::unique_ptr<IByteSource>(std::make_unique<FMemoryByteSource>(Zip));
	});
	Mods.Refresh();
	CHECK(Shows());
	CHECK(Asked == std::vector<std::string>{"content://downloads/7"});
	CHECK(Mods.WarningsOf("Cannot read texture pack") == 1);

	// The zip moved or deleted, and a link that is none.
	Mods.Library.SetLinkedPacks([](const std::string&) -> TResult<std::unique_ptr<IByteSource>> { return MakeError("no such file"); });
	Mods.Folder.Put("Damaged.zip.link", "content://downloads/8\nseven\n");
	Mods.Refresh();
	CHECK_FALSE(Shows());
	CHECK(Mods.WarningsOf("Cannot read texture pack") == 3);
}

TEST_CASE("A sprite's frame has the pictures it is drawn among read ahead, and one that blends where it does", "[textures]")
{
	// Four frames of a part each, 4 x 4 texels of a direct page that have the console's bit 15.
	FVram Vram;
	FVramImage Image{{320, 0, 16, 4}, {}};
	for (int32 Texel = 0; Texel < 16 * 4; ++Texel)
	{
		Image.Units.push_back(static_cast<uint16>(0x8001 + Texel));
	}
	Vram.Upload(Image);
	std::array<FSpriteQuad, 4> Frames;
	std::string Index;
	FLibrary Mods("WeltallSpriteFramesAhead");
	for (std::size_t Frame = 0; Frame < Frames.size(); ++Frame)
	{
		FSpriteQuad& Quad = Frames[Frame];
		Quad.Matrix = FGteMatrix::Identity();
		Quad.Corners = {{{-16, -32, 0}, {16, -32, 0}, {-16, 0, 0}, {16, 0, 0}}};
		Quad.U0 = static_cast<int16>(4 * Frame);
		Quad.U1 = static_cast<int16>(4 * Frame + 4);
		Quad.V1 = Quad.CellV1 = 4;
		Quad.TexturePage = 5 | 2 << 7;
		const std::array<const FSpriteQuad*, 1> Parts{&Quad};
		const auto Name = SpriteFrameNameOf(Vram, Parts);
		REQUIRE(Name);
		char Line[96];
		std::snprintf(Line, sizeof(Line), "%016llx p/%zu.png -2 -4 2 0 0 0 hero\n", static_cast<unsigned long long>(Name->Shown), Frame);
		Index += Line;
		Mods.Folder.Put("xhd_frames/p/" + std::to_string(Frame) + ".png", TextOf(SolidPng(16, 16)));
	}
	Mods.Folder.Put("xhd_frames/index.txt", Index);
	Mods.Configure(true, false);
	FTextureModLibrary& Library = Mods.Library;
	REQUIRE(Library.HasSpriteFrames());
	const auto Find = [&](std::size_t Frame)
	{
		const std::array<const FSpriteQuad*, 1> Parts{&Frames[Frame]};
		return Library.FindSpriteFrame(Vram, Parts, MostPixels);
	};

	// The first is waited for; the others come by themselves, and nothing waits for them.
	CHECK(Find(0).bPending);
	CHECK(Library.DecodesStarted() == 1);
	Library.FinishDecodes();
	const FSpriteFrameLookup First = Find(0);
	REQUIRE(First.Image);
	CHECK((First.Width == 4 && First.Height == 4 && First.Cuts.empty()));
	CHECK(First.Corners == FSpriteCorners{{{-16, -32}, {16, -32}, {-16, 0}, {16, 0}}});
	CHECK(First.Image->Rgba[3] == TexelKindAlpha::Plain);
	// One asked for while it is read ahead is waited for as any other.
	if (Find(1).bPending)
	{
		CHECK(Library.DecodesStarted() == 2);
		Library.FinishDecodes();
	}
	CHECK(Find(1).Image);
	const uint64 Started = Library.DecodesStarted();
	for (int32 Tries = 0; Tries < 500; ++Tries)
	{
		Library.CollectDecodes();
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
	}
	CHECK((Find(2).Image && Find(3).Image));
	CHECK(Library.DecodesStarted() == Started);

	// Drawn semi-transparent, its texels blend, and so does a picture of its own.
	Frames[0].ColorCode |= 1u << 25;
	CHECK(Find(0).bPending);
	Library.FinishDecodes();
	const FSpriteFrameLookup Blending = Find(0);
	REQUIRE(Blending.Image);
	CHECK(Blending.View != First.View);
	CHECK(Blending.Image->Rgba[3] == TexelKindAlpha::SemiTransparent);
	CHECK(Mods.Warnings.empty());
}

TEST_CASE("A picture the port shows in other colours is a pack's of the game's colours, painted in them", "[textures]")
{
	// Two frames of a part each, 4 x 4 texels of a 4-bit page: the left half her hair's colour, the right half her skin's.
	constexpr uint16 Orange = 31 | 18 << 5 | 5 << 10;
	constexpr uint16 Purple = 10 | 5 << 5 | 20 << 10;
	constexpr uint16 Skin = 31 | 26 << 5 | 21 << 10;
	std::vector<uint16> Own(16);
	Own[1] = Orange;
	Own[2] = Skin;
	FVramImage Clut{{0, 480, 16, 1}, Own};
	Clut.Units[1] = Purple;
	// What paints the pack's pictures so: whatever is as orange as her hair in the purple as far from it.
	const auto Paint = [](FImageRgba8& Image)
	{
		for (std::size_t At = 0; At < Image.Pixels.size(); At += 4)
		{
			if (Image.Pixels[At + 2] < 100)
			{
				std::swap(Image.Pixels[At], Image.Pixels[At + 2]);
			}
		}
	};
	Clut.Own = std::make_shared<const FVramOwn>(FVramOwn{Own, Paint});
	FVramImage Cells{{320, 0, 2, 4}, {}};
	for (int32 Unit = 0; Unit < 2 * 4; ++Unit)
	{
		Cells.Units.push_back(Unit == 7 ? 0x2212 : 0x2211);
	}
	FVram Vram;
	Vram.Upload(Cells);
	Vram.Upload(Clut);

	// The pack's: painted a little lighter than the game's orange, and near its skin.
	constexpr FColor Hair{255, 156, 48, 255};
	constexpr FColor Face{250, 212, 176, 255};
	const auto Painted = [&](int32 Width, int32 Height)
	{
		std::vector<uint8> Rgba;
		for (int32 Pixel = 0; Pixel < Width * Height; ++Pixel)
		{
			const FColor& Color = Pixel % Width < Width / 2 ? Hair : Face;
			Rgba.insert(Rgba.end(), Color.begin(), Color.end());
		}
		return TextOf(WritePng(Rgba, Width, Height));
	};
	const auto IsRepainted = [&](const FTextureModImage& Image)
	{
		constexpr FColor Repainted{48, 156, 255, 255};
		return std::equal(Repainted.begin(), Repainted.end(), Image.Rgba.begin()) && std::equal(Face.begin(), Face.end(), Image.Rgba.begin() + (Image.Width - 1) * 4);
	};

	std::array<FSpriteQuad, 2> Frames;
	std::string Index;
	FLibrary Mods("WeltallRecolouredPictures");
	for (std::size_t Frame = 0; Frame < Frames.size(); ++Frame)
	{
		FSpriteQuad& Quad = Frames[Frame];
		Quad.Matrix = FGteMatrix::Identity();
		Quad.Corners = {{{-16, -32, 0}, {16, -32, 0}, {-16, 0, 0}, {16, 0, 0}}};
		Quad.U0 = static_cast<int16>(4 * Frame);
		Quad.U1 = static_cast<int16>(4 * Frame + 4);
		Quad.V1 = Quad.CellV1 = 4;
		Quad.TexturePage = 5;
		Quad.Clut = 480 << 6;
		const std::array<const FSpriteQuad*, 1> Parts{&Quad};
		const auto Name = SpriteFrameNameOf(Vram, Parts, EVramUnits::Own);
		REQUIRE(Name);
		CHECK(Name->Shown != SpriteFrameNameOf(Vram, Parts)->Shown);
		char Line[96];
		std::snprintf(Line, sizeof(Line), "%016llx p/%zu.png -2 -4 2 0 0 0 hero\n", static_cast<unsigned long long>(Name->Shown), Frame);
		Index += Line;
		Mods.Folder.Put("xhd_frames/p/" + std::to_string(Frame) + ".png", Painted(16, 16));
	}
	Mods.Folder.Put("xhd_frames/index.txt", Index);
	Mods.Folder.Put("Xenogears-texture-replacements/" + PackName(Cells.Units, Own) + ".png", Painted(16, 16));
	Mods.Configure(true, false);
	FTextureModLibrary& Library = Mods.Library;

	// A sprite's whole frame, and the others of its group read ahead in the same colours.
	const auto Find = [&](std::size_t Frame)
	{
		const std::array<const FSpriteQuad*, 1> Parts{&Frames[Frame]};
		return Library.FindSpriteFrame(Vram, Parts, MostPixels);
	};
	CHECK(Find(0).bPending);
	Library.FinishDecodes();
	const FSpriteFrameLookup Whole = Find(0);
	REQUIRE(Whole.Image);
	CHECK(IsRepainted(*Whole.Image));
	for (int32 Tries = 0; Tries < 500 && Library.DecodesStarted() == 1; ++Tries)
	{
		Library.CollectDecodes();
		std::this_thread::sleep_for(std::chrono::milliseconds(2));
		if (Tries == 100)
		{
			CHECK(Find(1).Image);
			break;
		}
	}
	CHECK(Library.DecodesStarted() == 1);

	// An upload's picture, laid over the region it is drawn from.
	const FTextureRegion Region{PackTextureView({320, 0, ETextureDepth::Indexed4}, {0, 480}), 0, 0, 8, 4};
	const uint64 Key = TextureRegionKey(Vram, Region);
	CHECK(Library.FindPacked(Vram, Region, Key, MostPixels).bPending);
	Library.FinishDecodes();
	const FTextureModLookup Packed = Library.FindPacked(Vram, Region, Key, MostPixels);
	REQUIRE(Packed.Image);
	CHECK(IsRepainted(*Packed.Image));
	std::vector<FTextureRegion> Parts;
	Library.AddPackedPartRegions(Vram, WholeTextureView(Region.View), Parts);
	CHECK(Parts == std::vector<FTextureRegion>{Region});

	// In the game's colours, or in colours nobody told the game's of, nothing is moved or found.
	Clut.Own.reset();
	Vram.Upload(Clut);
	CHECK_FALSE((Find(0).Image || Library.FindPacked(Vram, Region, Key, MostPixels).Image));
	Clut.Units = Own;
	Vram.Upload(Clut);
	CHECK(Find(0).bPending);
	Library.FinishDecodes();
	const FSpriteFrameLookup Plain = Find(0);
	REQUIRE(Plain.Image);
	CHECK(Plain.View != Whole.View);
	CHECK(std::equal(Hair.begin(), Hair.end(), Plain.Image->Rgba.begin()));
	CHECK(Mods.Warnings.empty());
}
