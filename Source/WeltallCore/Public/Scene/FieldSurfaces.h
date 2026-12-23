#pragma once

#include "Graphics/SurfacePictures.h"
#include "Scene/ScenePictures.h"

#include <map>
#include <optional>
#include <span>
#include <vector>

namespace Weltall
{
	struct FFieldScene;

	/**
	 * What a field's scenery draws from the pictures texture packs hold of whole surfaces (FSurfacePictures): for each of its
	 * polygons that has one while its page is as the picture was made from, the picture, once it has been read.
	 */
	class FFieldSurfaces
	{
	public:
		/**
		 * Finds them for the scene with VRAM as it is now, bNewScene saying it is another than the one last asked about, Now
		 * the time in seconds; Packs null: none are in use. True when they are not what they were when it last said so: the
		 * scene's mesh is to be made with them again.
		 */
		WELTALLCORE_API bool Follow(IScenePictures* Packs, const FFieldScene& Scene, bool bNewScene, const FVram& Vram, double Now);

		struct FPolygon
		{
			uint32 Index = 0;
			FSurfacePicture Picture;
		};
		/** The scene's polygons that draw a picture, and the pictures. */
		std::span<const FPolygon> Polygons() const { return Drawn; }
		std::span<const FDrawnPicture> Pictures() const { return DrawnPictures; }

	private:
		/** A polygon a pack has a picture of in some state of its page, and the one for its state now, if any. */
		struct FCandidate
		{
			uint32 Index = 0;
			uint32 Number = 0;
			const FSurfacePictures::FPart* Part = nullptr;
			const FSurfacePicture* Picture = nullptr;
		};

		/** The candidates that read one view, and the state of its page they were last looked up for. */
		struct FPage
		{
			uint32 View = 0;
			std::optional<uint32> State;
			std::vector<FCandidate> Candidates;
		};

		struct FFile
		{
			std::shared_ptr<const FTextureModImage> Image;
			bool bPending = true;
		};

		void Collect(const FFieldScene& Scene, const FSurfacePictures& Surfaces);
		/** The files the candidates' pictures lie on, as many as MostPixels have room for, the most drawn first. */
		void ChooseFiles(int64 MostPixels);
		void Empty();

		uint64 Generation = 0;
		std::vector<FPage> Pages;
		std::map<uint32, FFile> Files;
		std::vector<FPolygon> Drawn;
		std::vector<FDrawnPicture> DrawnPictures;
		/** Whether the scene's mesh was last made with any. */
		bool bInMesh = false;
		/** What was found since the mesh was last to be made, and when that was. */
		bool bStale = false;
		double LastMade = 0.0;
	};
}
