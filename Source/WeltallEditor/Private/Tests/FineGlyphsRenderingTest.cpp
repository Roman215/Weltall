#include "Misc/AutomationTest.h"
#include "OffscreenRender.h"
#include "Presentation/DrawList.h"
#include "Rendering/DrawListRendering.h"
#include "Rendering/VramTexture.h"
#include "RenderingThread.h"
#include "Text/FineGlyphs.h"
#include "Text/MesRender.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	bool NearColour(const FColor& Pixel, int32 R, int32 G, int32 B, int32 Within = 3)
	{
		return FMath::Abs(Pixel.R - R) <= Within && FMath::Abs(Pixel.G - G) <= Within && FMath::Abs(Pixel.B - B) <= Within;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFineGlyphsTest, "Weltall.Rendering.TextIsDrawnInAFinerFont",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFineGlyphsTest::RunTest(const FString&)
{
	// A font whose two glyphs are blank at the game's size, so that what shows comes from the finer font: in the first an upright
	// line half a pixel wide from the fifth pixel of the letter, in the second a block of two pixels at its left.
	constexpr int32 Scale = 8;
	std::vector<Weltall::uint8> File = {0x3A, 0x01, 0x0E, 0x00, 0xFE, 0x00, 0x2C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00};
	File.resize(File.size() + 2 * Weltall::FMesFont::GlyphBytes, 0);
	const std::vector<Weltall::uint8> Box(Weltall::FMesFont::GlyphBytes, 0);
	Weltall::TResult<Weltall::FMesFont> Font = Weltall::FMesFont::Parse(File, Box);
	if (!TestTrue(TEXT("The font is read"), static_cast<bool>(Font)))
	{
		return false;
	}
	const auto Letter = [](int32 FirstEighth, int32 EndEighth)
	{
		std::vector<Weltall::uint8> Covered(static_cast<std::size_t>(12 * Scale * 11 * Scale), 0);
		for (int32 Y = 2 * Scale; Y < 9 * Scale; ++Y)
		{
			for (int32 X = FirstEighth; X < EndEighth; ++X)
			{
				Covered[static_cast<std::size_t>(Y * 12 * Scale + X)] = 255;
			}
		}
		return Covered;
	};
	Weltall::FFineGlyphs Glyphs = Weltall::FFineGlyphs::Make(Scale, 16);
	Glyphs.Draw(0, Letter(4 * Scale, 4 * Scale + Scale / 2));
	Glyphs.Draw(1, Letter(0, 2 * Scale));
	Font->SetFineGlyphs(std::make_shared<const Weltall::FFineGlyphs>(std::move(Glyphs)), {{0x10, 0}, {0x11, 1}});

	// The first in an image's even line, the second in its odd one, each line with its palette: white letters, almost black outlines.
	Weltall::FVram Vram;
	Weltall::FVramImage Image;
	Image.Rect = {320, 0, 3, 13};
	Image.Blank(3 * 13);
	const Weltall::FMesImage Typed = Weltall::MesImageOf(&*Font, Image);
	Weltall::DrawMesGlyph(&*Font, {0, 0x10}, Typed, 0, 0);
	Weltall::DrawMesGlyph(&*Font, {0, 0x11}, Typed, 0, 1);
	Vram.Upload(Image);
	constexpr Weltall::uint16 Dark = 0x0421;
	const std::array<Weltall::uint16, 4> Colours = {0, 0x7FFF, Dark, 0x7FFF};
	std::vector<Weltall::uint16> Even;
	std::vector<Weltall::uint16> Odd;
	std::vector<Weltall::uint16> Added;
	for (std::size_t Index = 0; Index < 16; ++Index)
	{
		Even.push_back(Colours[Index & 3]);
		Odd.push_back(Colours[Index >> 2]);
		Added.push_back((Index & 1) != 0 ? Weltall::uint16{0xFFFF} : Weltall::uint16{0});
	}
	Vram.Upload({{0, 480, 16, 1}, Even});
	Vram.Upload({{16, 480, 16, 1}, Odd});
	Vram.Upload({{32, 480, 16, 1}, Added});

	FVramTexture Texture;
	BeginInitResource(&Texture);
	Texture.Follow(Vram);
	const auto Draw = [&Texture](int32 Clut, FIntPoint Size, bool bAdded)
	{
		const Weltall::FDrawColor Blue{0, 0, 128};
		Weltall::FDrawList List;
		List.Primitives.push_back(Weltall::MakeGouraudRect({0, 0, 12, 13}, {Blue, Blue, Blue, Blue}));
		Weltall::FDrawTexture Page{0, {320, 0, Weltall::ETextureDepth::Indexed4, bAdded ? Weltall::EBlendMode::Add : Weltall::EBlendMode::Average}, {Clut, 480}};
		Weltall::FDrawPrimitive Sprite = Weltall::MakeSprite(0, 0, 12, 13, Page, 0, 0);
		if (bAdded)
		{
			Sprite.Blend = Weltall::EDrawBlend::SemiTransparent;
		}
		List.Primitives.push_back(Sprite);
		return RenderPassesOffscreen(Size, [&Texture, &List, Size](FRDGBuilder& GraphBuilder, FRDGTextureRef Color)
		{
			AddDrawListPasses(GraphBuilder, Texture, FDrawListFrame{&List}, Color, FIntRect(0, 0, Size.X, Size.Y), {12, 13});
		});
	};

	// Four pixels of the output to the game's one: the line two pixels wide, its outline a pixel of the game's each side.
	const TArray<FColor> Fine = Draw(0, {48, 52}, false);
	if (TestEqual(TEXT("The fine text is read"), Fine.Num(), 48 * 52))
	{
		const auto At = [&Fine](int32 X) { return Fine[24 * 48 + X]; };
		TestTrue(TEXT("The line's first pixel is the letter"), NearColour(At(20), 255, 255, 255));
		TestTrue(TEXT("The line's second pixel is the letter"), NearColour(At(21), 255, 255, 255));
		TestTrue(TEXT("Half a pixel of the game's on is its outline"), NearColour(At(22), 8, 8, 8));
		TestTrue(TEXT("The outline reaches a pixel left"), NearColour(At(16), 8, 8, 8));
		TestTrue(TEXT("The outline ends there"), NearColour(At(15), 0, 0, 128));
		TestTrue(TEXT("The outline reaches a pixel right"), NearColour(At(25), 8, 8, 8));
		TestTrue(TEXT("Nothing past it"), NearColour(At(26), 0, 0, 128));
		TestTrue(TEXT("Nothing of the odd line"), NearColour(At(6), 0, 0, 128));
	}
	// The other palette shows the other line.
	const TArray<FColor> Other = Draw(16, {48, 52}, false);
	if (TestEqual(TEXT("The odd line is read"), Other.Num(), 48 * 52))
	{
		TestTrue(TEXT("Its letter"), NearColour(Other[24 * 48 + 6], 255, 255, 255));
		TestTrue(TEXT("Nothing of the even line"), NearColour(Other[24 * 48 + 20], 0, 0, 128));
	}
	// At the game's own size a pixel takes the share of each: half letter and half outline, then half outline over what is behind.
	const TArray<FColor> Small = Draw(0, {12, 13}, false);
	if (TestEqual(TEXT("The small text is read"), Small.Num(), 12 * 13))
	{
		TestTrue(TEXT("The line's pixel is half letter, half outline"), NearColour(Small[6 * 12 + 5], 132, 132, 132, 4));
		TestTrue(TEXT("The pixel after it is half outline"), NearColour(Small[6 * 12 + 6], 4, 4, 68, 4));
	}
	// Text that adds its light gives half of it to a pixel half covered.
	const TArray<FColor> Lit = Draw(32, {12, 13}, true);
	if (TestEqual(TEXT("The added text is read"), Lit.Num(), 12 * 13))
	{
		TestTrue(TEXT("The line's pixel is half lit"), NearColour(Lit[6 * 12 + 5], 128, 128, 255, 4));
		TestTrue(TEXT("The pixel after it is not"), NearColour(Lit[6 * 12 + 6], 0, 0, 128));
	}

	// Text uploaded over in the game's own font is drawn as VRAM holds it.
	Image.Glyphs = {};
	std::fill(Image.Units.begin(), Image.Units.end(), Weltall::uint16{0x3333});
	Vram.Upload(Image);
	Texture.Follow(Vram);
	const TArray<FColor> Plain = Draw(0, {48, 52}, false);
	if (TestEqual(TEXT("The plain text is read"), Plain.Num(), 48 * 52))
	{
		TestTrue(TEXT("Every pixel is VRAM's"), NearColour(Plain[24 * 48 + 2], 255, 255, 255) && NearColour(Plain[24 * 48 + 40], 255, 255, 255));
	}
	BeginReleaseResource(&Texture);
	FlushRenderingCommands();
	return true;
}

#endif
