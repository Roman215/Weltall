#pragma once

#include "Battle/Show/BattleShowTransition.h"
#include "Scene/FieldPictureDraw.h"

#include <vector>

namespace Weltall
{
	/**
	 * The drawing of a frame of a battle's opening transition: the picture of the screen before the battle in triangles,
	 * each showing its piece of the picture, over the frame's background, the triangles past the screen's sides included.
	 */
	struct FBattleTransitionDraw
	{
		/** Per vertex, three a triangle, in the order they are drawn: where it lies on the 320 x 224 screen (xy) and the pixel of the picture it shows (zw). */
		std::vector<FFloat4> Vertices;
		/** Per vertex, its modulation of the picture (a colour of 128 is 1). */
		std::vector<float> Shades;
		/** How the triangles are drawn over the background and one another. */
		EFieldPictureBlend Blend = EFieldPictureBlend::Opaque;
		FFloat3 Background;
	};

	/** The triangles over Area of a target, where the battle's screen lies, showing the picture of an area of its size; Draw's vertices, which must outlive them. */
	WELTALLCORE_API FFieldPictureDraw BattleTransitionTriangles(const FBattleTransitionDraw& Draw, const FDisplayRect& Area);

	/**
	 * Makes a transition's drawing at the display's rate: each triangle where the transition's latest frame put it, or
	 * Alpha of the way there from the frame before's.
	 */
	class FBattleTransitionDrawBuilder
	{
	public:
		/** Another transition begins: nothing of the last one is kept. */
		WELTALLCORE_API void Reset();

		/**
		 * The default transition's shards, opaque over a background that fades from white. Frame counts the transition's
		 * frames run, which tells a new frame from the one already seen. Reuses Draw's memory.
		 */
		WELTALLCORE_API void Build(const FBattleDefaultTransition& Transition, int32 Frame, float Alpha, FBattleTransitionDraw& Draw);

		/** A setup transition's mesh as its frame drew it into Buffer, blended over black. */
		WELTALLCORE_API void Build(const FBattleScreenMesh& Mesh, int32 Buffer, int32 Frame, float Alpha, FBattleTransitionDraw& Draw);

	private:
		/** A triangle as a frame drew it. */
		struct FTriangle
		{
			FFloat2 Corners[3];
			float Shades[3] = {};
			FFloat2 Pixels[3];
			/** The ordering table's entry; None when it was not drawn. */
			int32 Entry = None;
		};

		static constexpr int32 None = -1;

		/** Whether Frame is a new one: then Previous holds the last and Latest waits to be filled. */
		bool BeginFrame(int32 Frame);
		void Take(const FBattleDefaultTransition& Transition);
		void Take(const FBattleScreenMesh& Mesh, int32 Buffer);
		/** The drawing order of Latest, then the drawing Alpha of the way from Previous. */
		void Finish(float Alpha, FBattleTransitionDraw& Draw);

		std::vector<FTriangle> Latest;
		std::vector<FTriangle> Previous;
		std::vector<std::size_t> Order;
		std::vector<FBattleMeshTriangle> MeshTriangles;
		float Backgrounds[2] = {0.0f, 0.0f};
		int32 LatestFrame = None;
		bool bPrevious = false;
		bool bNewFrame = false;
	};
}
