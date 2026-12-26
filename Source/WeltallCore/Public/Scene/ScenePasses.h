#pragma once

#include "Scene/FieldSceneDraw.h"

#include <string_view>
#include <vector>

namespace Weltall
{
	/** What a scene's drawing asks of a GPU, the same on every frontend: its target, and each of its draws' states. */
	namespace ScenePasses
	{
		/** The field's screen, its view axis at its centre. */
		inline constexpr float ScreenWidth = 320.0f;
		inline constexpr float ScreenHeight = 224.0f;
		/** View units in front of the eye where the drawing clips; the depth is this over the view depth. */
		inline constexpr float NearPlane = 1.0f;
		inline constexpr int32 MsaaSamples = 4;
		inline constexpr int32 SupersamplingFactor = 2;
	}

	/**
	 * How many samples a pixel a scene's target has. The Adreno 6xx drivers of Android fail to make the scene's
	 * multisampled pipeline, which ends the app (seen on the 610, 650 and 660): one there, by the adapter's name in Vulkan,
	 * "Adreno (TM) 610"; empty anywhere else.
	 */
	WELTALLCORE_API int32 SceneSamples(EFieldAntiAliasing AntiAliasing, std::string_view AndroidAdapter = {});

	/**
	 * What of the scenes' pixel shader (FieldSceneRules.ush) one of its versions is compiled with. A scene is drawn with the one
	 * that has no more than it needs: what a shader holds takes a phone's GPU time even where it is not run.
	 */
	struct FScenePixelShader
	{
		/** REPLACED_TEXELS: pictures of texture packs stand for texels. */
		bool bReplaced = false;
		/** FILTERED_TEXELS: a filter other than the nearest texel; and UPSCALED_TEXELS, never without it. */
		bool bFiltered = false;
		bool bUpscaled = false;

		static constexpr uint32 Count = 6;
		/** Its number among the Count there are. */
		uint32 Index() const { return (bReplaced ? 1u : 0u) + (bUpscaled ? 4u : bFiltered ? 2u : 0u); }
	};

	/** The version for a scene's two filters as they are drawn, with or without pictures bound for its texels. */
	WELTALLCORE_API FScenePixelShader ScenePixelShader(EFieldTextureFilter Filter, EFieldTextureFilter SpriteFilter, bool bReplaced);

	enum class ESceneCompare : uint8
	{
		Always,
		/** The depth is reversed: the nearer is the greater. */
		GreaterEqual,
		Equal,
		NotEqual,
	};

	/** What a pixel drawn does to its stencil; one that is not leaves it. */
	enum class ESceneStencil : uint8
	{
		Keep,
		Replace,
		Zero,
	};

	/** How a draw meets the depth and the stencil, either face alike. */
	struct FSceneDepthState
	{
		ESceneCompare Depth = ESceneCompare::Always;
		bool bDepthWrite = false;
		bool bStencil = false;
		/** The reference compared with the stencil, both under StencilReads. */
		ESceneCompare Stencil = ESceneCompare::Always;
		ESceneStencil Drawn = ESceneStencil::Keep;
		uint8 StencilReads = 0;
		uint8 StencilWrites = 0;

		bool operator==(const FSceneDepthState&) const = default;

		/** Whether what it draws changes the depth or the stencil that later draws are tested against. */
		bool IsWriting() const { return bDepthWrite || Drawn != ESceneStencil::Keep; }

		/** A number of its own for each state. */
		uint32 Key() const
		{
			return static_cast<uint32>(Depth) | static_cast<uint32>(bDepthWrite) << 2 | static_cast<uint32>(bStencil) << 3 | static_cast<uint32>(Stencil) << 4
				| static_cast<uint32>(Drawn) << 6 | static_cast<uint32>(StencilReads) << 8 | static_cast<uint32>(StencilWrites) << 16;
		}
	};

	/** How a draw's pixels meet the target's colours; none touches its alpha. */
	enum class ESceneBlend : uint8
	{
		/** They write no colour. */
		None,
		Opaque,
		/** Between the two by the pixel's alpha. */
		Average,
		Add,
		/** The pixel taken from what is there. */
		Subtract,
	};

	/** One draw of a scene's corners with one state. */
	struct FSceneRunDraw
	{
		uint32 FirstVertex = 0;
		uint32 VertexCount = 0;
		/** Which texels the shader keeps (EFieldPass). */
		uint8 Pass = 0;
		ESceneBlend Blend = ESceneBlend::Opaque;
		/** Only depth, of polygons without a hole: its shader reads nothing. */
		bool bWhole = false;
		FSceneDepthState Depth;
		uint8 StencilReference = 0;
		/** How far from their entries' far edges or their own depth its polygons stand, the scenery's across their planes (bSlopeMargin). */
		float EntryMargin = 0.0f;
		bool bSlopeMargin = false;
		/** How far above their floors its shadows are tested, a character's and a gear's (none: at their own depth). */
		FFloat2 ShadowHeights;
		/** The new pixel's share, and the alpha an averaging blend goes by. */
		float ColorScale = 1.0f;
		float OutputAlpha = 1.0f;
	};

	/** The draws of Runs [First, End) of a scene, in their order. */
	WELTALLCORE_API std::vector<FSceneRunDraw> SceneRunDraws(const FFieldSceneDraw& Draw, int32 First, int32 End);

	/** The clip units, across and down, of a view point one unit across at a depth of one, on a target of this size. */
	WELTALLCORE_API FFloat2 SceneProjectionScale(const FFieldSceneDraw& Draw, int32 Width, int32 Height);

	/** Maps the field's 320 x 224 screen into a target of this size (scale xy, then offset zw): its height fills the target's, centred across. */
	WELTALLCORE_API FFloat4 FieldScreenPlacement(int32 Width, int32 Height);

	/** The part of a target of this size the scene is drawn in: the scripts' drawing area; a scene before a picture within 21:9. */
	WELTALLCORE_API FDisplayRect SceneScissor(const FFieldSceneDraw& Draw, int32 Width, int32 Height);

	/**
	 * The triangles that draw a scene's screen wave from its picture so far, both on the 320 x 224 screen (FFieldPictureDraw's
	 * vertices): the whole target as it is, then the wave's grid, on a target wider than the screen across all of it.
	 */
	WELTALLCORE_API std::vector<FFloat4> SceneWaveVertices(const FFieldSceneDraw& Draw, int32 Width, int32 Height);
}
