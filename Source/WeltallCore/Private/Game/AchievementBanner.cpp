#include "Game/AchievementBanner.h"

#include "Graphics/Texture.h"
#include "Menu/OptionsText.h"

#include <algorithm>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr FScreenRect Screen{0, 0, 320, 224};
		constexpr int32 FullStrength = 255;
		/** Under a save state's line, as far from the screen's edge. */
		constexpr int32 PictureX = 12;
		constexpr int32 PictureY = 28;
		constexpr int32 PictureSize = 32;
		constexpr int32 PictureTexels = 64;
		constexpr int32 LinesX = PictureX + PictureSize + 6;
		constexpr std::array<int32, 2> LinesY = {PictureY + 2, PictureY + 17};
		/** A title beside its points, to the screen's edge: in the font's 8-pixel letters. */
		constexpr int32 TitleLetters = 26;
		constexpr std::size_t PicturePart = 2;

		FDrawColor Grey(int32 Level)
		{
			const uint8 Value = static_cast<uint8>(std::clamp(Level, 0, FullStrength));
			return {Value, Value, Value};
		}

		/** The picture's square of the screen, blended as Blend says. */
		FDrawPrimitive PictureQuad(EBlendMode Blend, FDrawColor Color, bool bTextured)
		{
			FDrawTexture Texture;
			Texture.Page.Depth = ETextureDepth::Direct15;
			Texture.Page.Blend = Blend;
			FDrawPrimitive Quad = MakeSprite(PictureX, PictureY, PictureSize, PictureSize, Texture, 0, 0, Color);
			for (FDrawVertex& Corner : Quad.Corners)
			{
				Corner.U *= static_cast<float>(PictureTexels / PictureSize);
				Corner.V *= static_cast<float>(PictureTexels / PictureSize);
			}
			if (!bTextured)
			{
				Quad.Texture.reset();
				Quad.UntexturedBlend = Blend;
			}
			Quad.Blend = EDrawBlend::SemiTransparent;
			Quad.Clip = Screen;
			return Quad;
		}
	}

	void FAchievementBanner::Show(const std::string& Title, int32 Points, std::string Picture)
	{
		Waiting.push_back({OptionsText::Shorten(Title, TitleLetters) + " (" + std::to_string(Points) + ")", std::move(Picture)});
	}

	void FAchievementBanner::Advance(double Seconds)
	{
		if (Waiting.empty())
		{
			return;
		}
		Age += Seconds;
		if (Age >= HoldSeconds + FadeSeconds)
		{
			Waiting.pop_front();
			Age = 0.0;
			bPictured = false;
		}
	}

	std::string FAchievementBanner::WantedPicture() const
	{
		return Waiting.empty() || bPictured ? std::string() : Waiting.front().Picture;
	}

	void FAchievementBanner::SetPicture(const FImageRgba8& Image)
	{
		FVramImage Texture;
		Texture.Rect = {0, 0, PictureTexels, PictureTexels};
		Texture.bSeparateTexture = true;
		Texture.Units.reserve(static_cast<std::size_t>(PictureTexels * PictureTexels));
		for (int32 Y = 0; Y < PictureTexels; ++Y)
		{
			for (int32 X = 0; X < PictureTexels; ++X)
			{
				const std::size_t At = static_cast<std::size_t>(Y * Image.Height / PictureTexels) * static_cast<std::size_t>(Image.Width)
					+ static_cast<std::size_t>(X * Image.Width / PictureTexels);
				Texture.Units.push_back(DirectColor(&Image.Pixels[At * 4]));
			}
		}
		PictureVram.Upload(Texture);
		bPictured = true;
	}

	int32 FAchievementBanner::Strength() const
	{
		if (Waiting.empty())
		{
			return 0;
		}
		const double Remaining = 1.0 - (Age - HoldSeconds) / FadeSeconds;
		return std::clamp(static_cast<int32>(Remaining * FullStrength), 0, FullStrength);
	}

	void FAchievementBanner::Build(const FMesFont& Font, std::array<FDrawList, PartCount>& Out)
	{
		for (FDrawList& List : Out)
		{
			List.Primitives.clear();
		}
		const int32 Level = Strength();
		if (Level <= 0)
		{
			return;
		}
		Lines[0].Prepare(OptionsText::Achievements::OnUnlock, Font);
		Lines[1].Prepare(Waiting.front().Title, Font);
		for (std::size_t Line = 0; Line < Lines.size(); ++Line)
		{
			Lines[Line].Add(LinesX, LinesY[Line], Level, Screen, Out[Line]);
		}
		if (bPictured)
		{
			// What is behind it goes as the picture comes, whose texels are their own at half the colour's range.
			Out[PicturePart].Primitives.push_back(PictureQuad(EBlendMode::Subtract, Grey(Level), false));
			Out[PicturePart].Primitives.push_back(PictureQuad(EBlendMode::Add, Grey((Level + 1) / 2), true));
		}
	}

	const FVram& FAchievementBanner::Pictures(int32 Part) const
	{
		return Part < static_cast<int32>(Lines.size()) ? Lines[static_cast<std::size_t>(Part)].Pictures() : PictureVram;
	}
}
