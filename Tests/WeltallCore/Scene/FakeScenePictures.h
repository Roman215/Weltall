#pragma once

#include "Scene/ScenePictures.h"

#include <memory>
#include <optional>

namespace Weltall::Testing
{
	/** Texture packs as a test sets them: every picture asked for is being read until the scene waits or collects. */
	struct FFakeScenePictures final : IScenePictures
	{
		uint64 Generation() const override { return PacksGeneration; }

		bool HasSpriteFrames() const override { return SpriteFrame.has_value(); }
		FSpriteFrameLookup FindSpriteFrame(const FVram&, std::span<const FSpriteQuad* const> Parts, int64) override
		{
			++FramesAsked;
			PartsAsked = Parts.size();
			if (!SpriteFrame) return {};
			FSpriteFrameLookup Found = *SpriteFrame;
			if (IsReading())
			{
				Found.Image = nullptr;
				Found.bPending = true;
			}
			return Found;
		}

		bool HasSurfaces() const override { return SurfaceList.Num() > 0; }
		const FSurfacePictures& Surfaces() const override { return SurfaceList; }
		uint32 SurfacePageState(const FVram&, uint32) override { return 0; }
		FTextureModLookup FindSurface(uint32) override
		{
			FTextureModLookup Found;
			Found.bPending = IsReading();
			if (!Found.bPending) Found.Image = SurfaceImage;
			return Found;
		}
		const FWorldMapGroundPictures* FindWorldGround(uint64, int32, int32) override
		{
			++GroundsAsked;
			return Ground;
		}
		int64 MostSurfacePixels() const override { return SurfacePixels; }

		uint64 DecodesStarted() const override { return Started; }
		void WaitForSpriteFrames() override { bRead = bReadsInTime; }
		void CollectDecodes() override {}

		uint64 PacksGeneration = 1;
		std::optional<FSpriteFrameLookup> SpriteFrame;
		FSurfacePictures SurfaceList;
		std::shared_ptr<const FTextureModImage> SurfaceImage = std::make_shared<FTextureModImage>();
		int64 SurfacePixels = 1 << 20;
		/** Whether its pictures are read, and whether they are once the scene has waited for them. */
		bool bRead = false;
		bool bReadsInTime = true;
		int32 FramesAsked = 0;
		const FWorldMapGroundPictures* Ground = nullptr;
		int32 GroundsAsked = 0;
		std::size_t PartsAsked = 0;

	private:
		bool IsReading()
		{
			if (!bRead && Started == 0) ++Started;
			return !bRead;
		}

		uint64 Started = 0;
	};
}
