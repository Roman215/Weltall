#pragma once

#include "Display/DisplayDevice.h"
#include "Display/DisplayFrame.h"
#include "Kit/Gpu/GpuResource.h"

#include <array>
#include <cstddef>
#include <memory>
#include <optional>

namespace Weltall
{
	class FBattleScreenWaveFrames;
}

namespace Weltall::Sdl
{
	/** Where a frame is drawn: a target's size, the area of it the frame's picture takes, and whether the touch controls lie over that. */
	struct FFramePlace
	{
		int32 Width = 0;
		int32 Height = 0;
		FPictureArea Area;
		bool bTouchOverlay = false;

		bool operator==(const FFramePlace&) const = default;
	};

	/** The ways a display frame's picture is shown again, each of which has a texture of its own. */
	enum class EPictureUse : uint8
	{
		/** The picture's area alone. */
		Area,
		/** The whole of the target it was drawn on. */
		Target,
		/** The 320 x 224 screen, a texel a pixel of it, as VRAM holds it. */
		Screen,
		Count,
	};

	/** The picture of a display frame, its textures drawn when a frame first shows them (FFrameRenderer). */
	class FPictureTextures final : public IDisplayPicture
	{
	public:
		explicit FPictureTextures(FDisplayFrame InShown) : ShownFrame(std::move(InShown)) {}

		const FDisplayFrame& Shown() const { return ShownFrame; }

		/** The texture for a use, drawn at Place; null where it has not been drawn there. */
		SDL_GPUTexture* Drawn(EPictureUse Use, const FFramePlace& Place) const;

		/** The texture for a use made anew for Place, for the frame to be drawn into; null where the GPU has no room. */
		SDL_GPUTexture* Make(EPictureUse Use, const FFramePlace& Place, SDL_GPUDevice* Device, SDL_GPUTextureFormat Format);

	private:
		struct FKept
		{
			SdlKit::FGpuTexture Texture;
			FFramePlace Place;
		};

		FDisplayFrame ShownFrame;
		std::array<FKept, static_cast<std::size_t>(EPictureUse::Count)> Uses;
	};

	/** Two pictures of a target's size, each frame drawn into one over what it still holds, and how far those frames have come. */
	class FPictureBuffers final : public IDisplayBuffers
	{
	public:
		FPictureBuffers();
		~FPictureBuffers() override;

		/** Makes the pictures for Place where they are not there yet: true when they are new, holding nothing. */
		bool Fit(const FFramePlace& Place, SDL_GPUDevice* Device, SDL_GPUTextureFormat Format);
		/** Null where the GPU has no room. */
		SDL_GPUTexture* Texture(int32 Index) const { return Textures[static_cast<std::size_t>(Index & 1)].Get(); }

		/** The arena's demonstration: the buffer drawn into last, and the program's pass it was drawn in. */
		int32 Shown = 0;
		std::optional<uint32> PassDrawn;

		/** A battle's screen wave: its triangles, how many of its frames are drawn, and the furthest place a frame showed. */
		std::unique_ptr<FBattleScreenWaveFrames> WaveFrames;
		int32 WaveDrawn = 0;
		float WaveFurthest = 0.0f;

	private:
		std::array<SdlKit::FGpuTexture, 2> Textures;
		FFramePlace Drawn;
	};
}
