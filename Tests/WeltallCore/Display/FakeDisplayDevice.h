#pragma once

#include "Display/DisplayDevice.h"
#include "Display/DisplayFrame.h"
#include "Graphics/Mdec.h"
#include "Graphics/TexelKinds.h"
#include "Graphics/Vram.h"
#include "Media/MovieSubtitles.h"
#include "Scene/FieldSceneDraw.h"

#include <memory>
#include <utility>
#include <vector>

namespace Weltall::Testing
{
	/** A display device without a GPU: what was asked of it, and the VRAMs as they were last followed. */
	struct FFakeDisplayDevice final : IDisplayDevice
	{
		/** Pictures of one kind of texel that stand for every texel of a VRAM. */
		struct FReplacedKept final : IReplacedTexels
		{
			uint64 Set() const override { return Number; }
			uint8 KindsWithin(uint32, const FTexelRect&, bool, uint8) const override { return Kinds; }

			uint64 Number = 0;
			uint8 Kinds = 0;
		};

		struct FVramKept final : IDisplayVram
		{
			explicit FVramKept(std::shared_ptr<const uint8> InPictureKinds) : PictureKinds(std::move(InPictureKinds)) {}

			void SetUpscaled(bool bInUpscaled) override { bUpscaled = bInUpscaled; }

			bool Follow(const FVram& Vram) override
			{
				++Follows;
				if (Kept != nullptr && Lineage == Vram.Lineage() && Revision == Vram.Revision())
				{
					return false;
				}
				Kept = std::make_unique<FVram>(Vram);
				Lineage = Vram.Lineage();
				Revision = Vram.Revision();
				return true;
			}

			void WriteScreen(std::span<const FDisplayScreenWrite> InWritten) override { Written.assign(InWritten.begin(), InWritten.end()); }

			void FollowPictures(const FVram& Vram, const FDisplayTextureUses& Uses) override
			{
				PicturesRevision = Vram.Revision();
				ModelsUsed = Uses.Models.size();
				SheetsUsed = Uses.Sheets.size();
				if (Stands.Kinds != *PictureKinds)
				{
					Stands.Kinds = *PictureKinds;
					++Stands.Number;
				}
			}

			const IReplacedTexels& Replaced() const override { return Stands; }

			std::unique_ptr<FVram> Kept;
			uint32 Lineage = 0;
			uint32 Revision = 0;
			int32 Follows = 0;
			bool bUpscaled = false;
			std::vector<FDisplayScreenWrite> Written;
			/** The VRAM and the models' pictures and sheets the packs' pictures were last followed for. */
			uint32 PicturesRevision = 0;
			std::size_t ModelsUsed = 0;
			std::size_t SheetsUsed = 0;
			std::shared_ptr<const uint8> PictureKinds;
			FReplacedKept Stands;
		};

		struct FMeshKept final : IDisplaySceneMesh
		{
			explicit FMeshKept(FFieldSceneMesh InMesh) : Kept(std::move(InMesh)) {}
			const FFieldSceneMesh& Mesh() const override { return Kept; }

			const FFieldSceneMesh Kept;
		};

		struct FPictureKept final : IDisplayPicture
		{
			FDisplayFrame Shown;
		};

		struct FBuffersKept final : IDisplayBuffers
		{
		};

		struct FMovieLineKept final : IDisplayMovieLine
		{
			int32 Width = 0;
			int32 Height = 0;
		};

		struct FMoviePictureKept final : IDisplayMoviePicture
		{
			std::shared_ptr<const FMdecPicture> Picture;
			EMovieFilter Filter = EMovieFilter::Smooth;
			std::shared_ptr<IDisplayMovieLine> Line;
		};

		std::shared_ptr<IDisplayVram> MakeVram() override { return Vrams.emplace_back(std::make_shared<FVramKept>(PictureKinds)); }

		std::shared_ptr<IDisplayMovieLine> MakeMovieLine(const FMovieSubtitlePicture&, int32 Width, int32 Height) override
		{
			++LinesMade;
			const auto Line = std::make_shared<FMovieLineKept>();
			Line->Width = Width;
			Line->Height = Height;
			return Line;
		}

		std::shared_ptr<IDisplayMoviePicture> MakeMoviePicture(const std::shared_ptr<const FMdecPicture>& Picture, EMovieFilter Filter,
			std::shared_ptr<IDisplayMovieLine> Line) override
		{
			++PicturesMade;
			const auto Made = std::make_shared<FMoviePictureKept>();
			Made->Picture = Picture;
			Made->Filter = Filter;
			Made->Line = std::move(Line);
			return Made;
		}

		std::shared_ptr<const IDisplaySceneMesh> MakeSceneMesh(FFieldSceneMesh Mesh) override
		{
			++MeshesMade;
			return std::make_shared<FMeshKept>(std::move(Mesh));
		}

		std::shared_ptr<IDisplayPicture> MakePicture(FDisplayFrame Shown) override
		{
			const auto Made = std::make_shared<FPictureKept>();
			Made->Shown = std::move(Shown);
			return Pictures.emplace_back(Made);
		}

		std::shared_ptr<IDisplayBuffers> MakeBuffers() override
		{
			++BuffersMade;
			return std::make_shared<FBuffersKept>();
		}

		IScenePictures* Packs() override { return TexturePacks; }

		std::vector<std::shared_ptr<FVramKept>> Vrams;
		int32 LinesMade = 0;
		int32 PicturesMade = 0;
		int32 MeshesMade = 0;
		int32 BuffersMade = 0;
		/** The pictures of display frames, in the order they were made. */
		std::vector<std::shared_ptr<FPictureKept>> Pictures;
		/** The kinds of texel (TexelKinds) of the pictures the VRAMs' next FollowPictures bind; 0 while they bind none. */
		std::shared_ptr<uint8> PictureKinds = std::make_shared<uint8>(uint8{0});
		/** The texture packs in use, null for none. */
		IScenePictures* TexturePacks = nullptr;
	};
}
