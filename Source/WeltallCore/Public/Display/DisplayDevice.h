#pragma once

#include "Field/FieldRenderOptions.h"
#include "Field/FieldScreenInVram.h"
#include "Foundation/Types.h"
#include "Graphics/TexturePictures.h"

#include <array>
#include <memory>
#include <span>

namespace Weltall
{
	class FFieldSceneMesh;
	class FVram;
	class IDisplayPicture;
	class IReplacedTexels;
	class IScenePictures;
	struct FDisplayFrame;
	struct FDrawList;
	struct FFieldSceneDraw;
	struct FMdecPicture;
	struct FMovieSubtitlePicture;

	/** Pixels of the screen a frame says VRAM holds, and the picture of the screen they are of; none: black. */
	struct FDisplayScreenWrite
	{
		FFieldScreenInVram Region;
		std::shared_ptr<IDisplayPicture> Picture;
	};

	/** What a captured frame draws from a VRAM, by which a texture pack's pictures are found for it. */
	struct FDisplayTextureUses
	{
		const FFieldSceneMesh* Mesh = nullptr;
		/** Null for none, as the lists. */
		std::array<const FFieldSceneDraw*, 3> Scenes{};
		std::array<const FDrawList*, 3> Lists{};
		/** The models' pictures, with the colours their loads gave them. */
		std::span<const FTexturePictureSeed> Models{};
		/** The pictures a sheet's frames draw. */
		std::span<const FTextureRegion> Sheets{};
	};

	/**
	 * A VRAM on a frontend's GPU, which the shaders read through pages and CLUTs as the console's GPU does. It follows the VRAM
	 * it is given: the frames captured after draw with it as it was then.
	 */
	class IDisplayVram
	{
	public:
		virtual ~IDisplayVram() = default;

		/** Whether the scenes drawn from it upscale its textures (UpscalesTextures), from the next Follow on. */
		virtual void SetUpscaled(bool bUpscaled) = 0;

		/** Takes the VRAM as it stands, unless it is as it was last taken; whether it took it. */
		virtual bool Follow(const FVram& Vram) = 0;

		/** Puts the screen's pixels, which the core's VRAM lacks, over what Follow took last. */
		virtual void WriteScreen(std::span<const FDisplayScreenWrite> Written) = 0;

		/** Binds the texture packs' pictures of what a frame draws from Vram, followed last. */
		virtual void FollowPictures(const FVram& Vram, const FDisplayTextureUses& Uses) = 0;

		/** What stands for its textures since FollowPictures was called last. */
		virtual const IReplacedTexels& Replaced() const = 0;
	};

	/** A movie's subtitle line on a frontend's GPU, in its place in the movie's picture. */
	class IDisplayMovieLine
	{
	public:
		virtual ~IDisplayMovieLine() = default;
	};

	/** A movie's picture on a frontend's GPU, as its filter brings it to the display, its subtitle line over it. */
	class IDisplayMoviePicture
	{
	public:
		virtual ~IDisplayMoviePicture() = default;
	};

	/** A 3D scene's mesh, and its buffers on a frontend's GPU. */
	class IDisplaySceneMesh
	{
	public:
		virtual ~IDisplaySceneMesh() = default;

		virtual const FFieldSceneMesh& Mesh() const = 0;
	};

	/**
	 * The picture of a display frame, as what the screen held is shown again: drawn when a frame first shows it, then kept, and
	 * drawn again only for a display or an area of another size.
	 */
	class IDisplayPicture
	{
	public:
		virtual ~IDisplayPicture() = default;
	};

	/**
	 * Two pictures as the console's two draw buffers it never clears, each frame drawn into one over what it still holds: the
	 * arena's demonstration's trails, or the frames of a battle's screen wave. A frontend keeps them for the frames that name
	 * them, as far as those have been drawn.
	 */
	class IDisplayBuffers
	{
	public:
		virtual ~IDisplayBuffers() = default;
	};

	/**
	 * What a frontend's GPU keeps for the game's display. The display's own objects ask for it as the game's frames go by and
	 * the frames captured hold on to it; the frontend draws the frames with it. Everything is made and followed on the
	 * game's thread, and may be let go on any.
	 */
	class IDisplayDevice
	{
	public:
		virtual ~IDisplayDevice() = default;

		virtual std::shared_ptr<IDisplayVram> MakeVram() = 0;

		/** A subtitle line in a movie's picture of Width x Height. */
		virtual std::shared_ptr<IDisplayMovieLine> MakeMovieLine(const FMovieSubtitlePicture& Line, int32 Width, int32 Height) = 0;

		/** A movie's picture, under Line where it has one. */
		virtual std::shared_ptr<IDisplayMoviePicture> MakeMoviePicture(const std::shared_ptr<const FMdecPicture>& Picture, EMovieFilter Filter,
			std::shared_ptr<IDisplayMovieLine> Line) = 0;

		virtual std::shared_ptr<const IDisplaySceneMesh> MakeSceneMesh(FFieldSceneMesh Mesh) = 0;

		/** The picture of Shown; of a frame without layers, black. */
		virtual std::shared_ptr<IDisplayPicture> MakePicture(FDisplayFrame Shown) = 0;

		/** Buffers no frame has been drawn into. */
		virtual std::shared_ptr<IDisplayBuffers> MakeBuffers() = 0;

		/** The whole pictures the player's texture packs hold; null while none are in use. */
		virtual IScenePictures* Packs() = 0;
	};
}
