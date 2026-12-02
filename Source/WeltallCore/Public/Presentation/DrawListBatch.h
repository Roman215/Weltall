#pragma once

#include "Foundation/Types.h"
#include "Graphics/Texture.h"
#include "Presentation/DrawList.h"
#include "Presentation/GameScreen.h"
#include "Presentation/ScreenLayout.h"

#include <cstddef>
#include <vector>

namespace Weltall
{
	/**
	 * One displayed frame of a screen's 2D layer: the latest tick's list, with the primitives that change between ticks
	 * drawn Alpha of the way from their partners in the tick before (MatchBlendKeys). Without a previous list everything
	 * is drawn as it is.
	 */
	struct FDrawListFrame
	{
		const FDrawList* Latest = nullptr;
		const FDrawList* Previous = nullptr;
		/** For each primitive of Latest, its partner's index in Previous, or -1. */
		const std::vector<int32>* Matches = nullptr;
		float Alpha = 1.0f;
		/** The stretch of Latest's primitives drawn: the whole list unless told otherwise. */
		std::size_t First = 0;
		std::size_t End = static_cast<std::size_t>(-1);
		/** Shift for right-anchored primitives, in output pixels. */
		int32 RightShift = 0;
		bool bHideRightAnchored = false;
	};

	/** Which pixels of a run the draw-list shaders keep (their DrawPass). */
	enum class EDrawListPass : uint32
	{
		Opaque = 0,
		/** A semi-transparent primitive's texels without bit 15, drawn opaque. */
		PlainTexels = 1,
		/** Its texels with bit 15, blended. */
		SemiTransparentTexels = 2,
		/** Every pixel blended. */
		BlendAll = 3,
	};

	/** The draw-list shaders' texture of a vertex with none. */
	inline constexpr uint32 DrawListNoTexture = 0xFFFF;
	/** The draw-list shaders' flag for texels multiplied by the color. */
	inline constexpr uint32 DrawListFlagModulate = 1;

	/** A corner of a triangle as the draw-list shaders read it, 64 bytes. */
	struct FDrawListVertex
	{
		/** Game-screen pixels. */
		float X = 0.0f;
		float Y = 0.0f;
		/** Texel units, rounded down per pixel. */
		float U = 0.0f;
		float V = 0.0f;
		/** 0-255 per channel. */
		float R = 0.0f;
		float G = 0.0f;
		float B = 0.0f;
		float A = 0.0f;
		/** The pixels drawn, in game-screen pixels: left, top, right and bottom (exclusive). */
		float ClipLeft = 0.0f;
		float ClipTop = 0.0f;
		float ClipRight = 0.0f;
		float ClipBottom = 0.0f;
		/** The texture's decoded layer, 0 drawing from VRAM, or DrawListNoTexture. */
		uint32 Texture = 0;
		uint32 Flags = 0;
		/** Drawing from VRAM, the texture's page and CLUT as PackTextureView packs them. */
		uint32 VramTexture = 0;
		/** The primitive's texels, first and last (u, v, u, v a byte each): a pixel on its very edge still takes one of its own. */
		uint32 TexelBounds = 0;
	};
	static_assert(sizeof(FDrawListVertex) == 64, "the draw-list shaders read 64-byte vertices");

	/** Consecutive triangles drawn with one state. */
	struct FDrawListRun
	{
		uint32 FirstVertex = 0;
		uint32 VertexCount = 0;
		EDrawListPass Pass = EDrawListPass::Opaque;
		EBlendMode Mode = EBlendMode::Average;
		/**
		 * The two draws of a semi-transparent textured primitive stay on their own: joining them to their neighbours'
		 * would change which pixels land over which.
		 */
		bool bJoinable = true;
	};

	/** How a run's new pixels meet the target's: the GPU's blend state for it. */
	enum class EDrawListBlend : uint8
	{
		/** Written as they are. */
		Replace,
		/** New times its alpha plus old times one less its alpha (the shader's alpha is 0.5). */
		Average,
		/** Old less new. */
		Subtract,
		/** Old plus new (the shader scales new by a quarter for B + F / 4). */
		Add,
	};

	WELTALLCORE_API EDrawListBlend BlendOf(const FDrawListRun& Run);
	/** The share of the new pixel the shader outputs: a quarter for B + F / 4, else all of it. */
	WELTALLCORE_API float ColorScaleOf(const FDrawListRun& Run);
	/** The alpha the shader outputs: 0.5 for averaging, else 1. */
	WELTALLCORE_API float OutputAlphaOf(const FDrawListRun& Run);

	/** Where a textured primitive's texels come from when they are decoded layers rather than VRAM itself. */
	class IDrawListLayers
	{
	public:
		virtual ~IDrawListLayers() = default;

		/** The layer a texture was decoded into, or DrawListNoTexture when it was not. */
		virtual uint32 LayerOf(const FDrawTexture& Texture) const = 0;
	};

	/** Where a frame is drawn: a target of Width x Height pixels with the game screen (Screen of its own pixels) filling ScreenRect of it. */
	struct FDrawListTarget
	{
		int32 Width = 0;
		int32 Height = 0;
		FDisplayRect ScreenRect;
		FScreenSize Screen;
	};

	/** A frame's triangles and the runs they are drawn in. */
	struct FDrawListBatch
	{
		std::vector<FDrawListVertex> Vertices;
		std::vector<FDrawListRun> Runs;
	};

	/**
	 * The triangles and runs that draw Frame into Target, Out's contents replaced: textured primitives take their
	 * texels from Layers, or with none from VRAM through their pages and CLUTs; a primitive whose texture is not among
	 * the layers is left out.
	 */
	WELTALLCORE_API void BuildDrawListBatch(const FDrawListFrame& Frame, const FDrawListTarget& Target, const IDrawListLayers* Layers, FDrawListBatch& Out);

	/** The target's rows a frame of Target may draw in: as on a television, nothing shows above or below the screen's. */
	WELTALLCORE_API FDisplayRect DrawListRows(const FDrawListTarget& Target);
}
