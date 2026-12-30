#pragma once

#include "Foundation/Types.h"
#include "Graphics/SpriteFramePictures.h"
#include "Graphics/SurfacePictures.h"
#include "Graphics/Texture.h"
#include "Graphics/TextureRegion.h"

#include <memory>
#include <span>
#include <vector>

namespace Weltall
{
	class FVram;
	class FWorldMapGroundPictures;

	/** A texture pack's picture ready for a frontend's GPU. */
	struct FTextureModImage
	{
		int32 Width = 0;
		int32 Height = 0;
		/** Its pixels in RGBA byte order; empty for one that goes to the GPU as its BC7 blocks. */
		std::vector<uint8> Rgba;
		/** Its blocks (Bc7Bytes). */
		std::vector<uint8> Blocks;
		/** A whole surface's, every pixel of which draws as a plain texel; it goes into an atlas of its own (FSurfaceAtlas). */
		bool bSurface = false;
		/**
		 * Its alpha is each pixel's kind (TexelKindAlpha), as a Beetle PSX HW pack's is. Otherwise a pixel takes the
		 * kind of the original texel under it, its alpha below one half leaving a hole.
		 */
		bool bKindsFromAlpha = false;
		/** What kinds of texel its pixels draw as, by squares of them, a row of squares after another (PictureKinds.h); empty where that was not found. */
		std::vector<uint8> Kinds;
		/** The kinds of all the squares together. */
		uint8 KindsOfAll = 0;

		int64 Bytes() const { return static_cast<int64>(Rgba.size() + Blocks.size()); }
	};

	/** What is known of a key's picture. */
	struct FTextureModLookup
	{
		std::shared_ptr<const FTextureModImage> Image;
		/** Being read in the background: asked again later, it may be there. */
		bool bPending = false;
		/** Larger than the pixels it was asked within. */
		bool bOverBudget = false;
	};

	/** What is known of a sprite's whole frame. */
	struct FSpriteFrameLookup
	{
		std::shared_ptr<const FTextureModImage> Image;
		/** The picture's size in the frame's own pixels. */
		int32 Width = 0;
		int32 Height = 0;
		/** Where its first column and row, its last column, its last row and both lie, in the space of the first part asked for. */
		FSpriteCorners Corners{};
		/**
		 * The picture's pixels at each part's corners, in the order asked for, where the parts lie too far apart for it to be
		 * drawn whole: each part shows its own piece. Else empty.
		 */
		std::vector<FSpriteCorners> Cuts;
		/** The view of its own the picture is drawn through (FDrawnPicture). */
		uint32 View = 0;
		bool bPending = false;
	};

	/**
	 * A picture of a texture pack's that a frame draws as it is rather than for texels VRAM holds: polygons draw it through a
	 * view of its own (one past PackTextureView's bits), whose texels are Region's, the picture stretched over them.
	 */
	struct FDrawnPicture
	{
		FTextureRegion Region;
		std::shared_ptr<const FTextureModImage> Image;

		/** The least view that is a picture's; the shaders read nothing from VRAM for one (PsxVram.ush). */
		static constexpr uint32 FirstView = 0x01000000;
		/** From this one on they are the pictures of whole surfaces, by their numbers (FSurfacePicture::File). */
		static constexpr uint32 FirstSurfaceView = 0x80000000;
		static bool IsView(uint32 View) { return View >= FirstView && View != NoTextureView; }
	};

	/**
	 * The whole pictures the player's texture packs hold, of sprites' frames and models' surfaces, as a scene's drawing asks
	 * for them: read in the background, each is there at a later call. The game's thread's.
	 */
	class IScenePictures
	{
	public:
		virtual ~IScenePictures() = default;

		/** Changes when the packs do: what was found before counts no more. */
		virtual uint64 Generation() const = 0;

		/** Whether packs' pictures of sprites' whole frames show. */
		virtual bool HasSpriteFrames() const = 0;
		/**
		 * The picture of the whole frame a sprite's parts draw from Vram, in the game's own order, of MaxPixels at most; none
		 * where no pack has one. For semi-transparent parts it is one that blends where theirs would.
		 */
		virtual FSpriteFrameLookup FindSpriteFrame(const FVram& Vram, std::span<const FSpriteQuad* const> Parts, int64 MaxPixels) = 0;

		/** Whether packs' pictures of models' whole surfaces show, and those pictures, until the next Generation. */
		virtual bool HasSurfaces() const = 0;
		virtual const FSurfacePictures& Surfaces() const = 0;
		/** The state of the page a view reads from Vram, by which those pictures tell what they were made from (AddPagePicture). */
		virtual uint32 SurfacePageState(const FVram& Vram, uint32 View) = 0;
		/** The picture of a file of the surfaces' or a ground's (FSurfacePicture::File, FWorldMapGroundPictures::FileOf). */
		virtual FTextureModLookup FindSurface(uint32 File) = 0;
		/**
		 * The pictures a pack holds of the world map ground whose blocks and textures come to Name (WorldMapGroundName), BlocksX x
		 * BlocksZ blocks; null where none shows, kept until the next Generation.
		 */
		virtual const FWorldMapGroundPictures* FindWorldGround(uint64 Name, int32 BlocksX, int32 BlocksZ) = 0;
		/** How many pixels of surfaces' pictures the GPU has room for at once, at the size the packs have them. */
		virtual int64 MostSurfacePixels() const = 0;

		/** How many readings have been started: a change means that waiting may bring something new. */
		virtual uint64 DecodesStarted() const = 0;
		/** Waits for the pictures of sprites' frames being read, for a few frames at most: they stand for all a sprite shows. */
		virtual void WaitForSpriteFrames() = 0;
		/** Takes in the pictures that have arrived. */
		virtual void CollectDecodes() = 0;
	};
}
