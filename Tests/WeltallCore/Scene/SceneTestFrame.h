#pragma once

#include "Field/FieldFrame.h"
#include "Field/FieldScene.h"
#include "Field/FieldSceneFrame.h"
#include "Graphics/MdlModel.h"

namespace Weltall::Testing
{
	/** A field's frame of quads 1000 units ahead of an eye that looks along z from the world's middle, H = 500: two units a pixel. */
	struct FSceneTestFrame
	{
		FSceneTestFrame()
		{
			Scene.Models.emplace_back().Parts.emplace_back();
			Frame.View.View = FGteMatrix::Identity();
			Frame.View.View.T = {0, 0, 1000};
			Frame.View.Scene = Frame.View.View;
			Frame.View.ScreenRotation = FGteMatrix::Identity();
			Frame.View.Billboard = FGteMatrix::Identity();
			Frame.View.ProjectionDistance = 500;
			Frame.bSceneDrawn = true;
		}

		/** A quad of the scenery's one model, its corners at X0, X1 across and Y0, Y1 down in the model's units. */
		void AddQuad(int16 X0, int16 Y0, int16 X1, int16 Y1)
		{
			FMdlPart& Part = Scene.Models.front().Parts.front();
			const uint16 First = static_cast<uint16>(Part.Vertices.size());
			Part.Vertices.insert(Part.Vertices.end(), {{X0, Y0, 0}, {X1, Y0, 0}, {X0, Y1, 0}, {X1, Y1, 0}});
			FMdlPrimitive& Primitive = Part.Primitives.emplace_back();
			Primitive.Type = EMdlPrimitiveType::StaticTexturedQuad;
			Primitive.Code = 0x2C;
			Primitive.Color = {128, 128, 128};
			Primitive.Vertices = {First, static_cast<uint16>(First + 1), static_cast<uint16>(First + 2), static_cast<uint16>(First + 3)};
			Primitive.Uvs = {FMdlUv{0, 0}, FMdlUv{15, 0}, FMdlUv{0, 15}, FMdlUv{15, 15}};
			FFieldScenePolygon& Polygon = Scene.Polygons.emplace_back();
			Polygon.Primitive = static_cast<uint16>(Part.Primitives.size() - 1);
			Polygon.Packet.Code = Primitive.Code;
			Polygon.Packet.Colors[0] = Primitive.Color;
		}

		/** Places the model and evaluates it, the scenery's polygons last in the order. */
		void Evaluate()
		{
			FFieldSceneObject& Object = Scene.Objects.emplace_back();
			Object.Placement = FGteMatrix::Identity();
			Object.Bounds = {{0, 0, 0}, 5000};
			Object.PolygonCount = static_cast<uint32>(Scene.Polygons.size());
			EvaluateFieldScene(Scene, Frame.View, EFieldCulling::InRange, Frame.Scenery);
			Frame.SceneryWorld.assign(Scene.Objects.size(), {});
			for (const uint32 Polygon : Frame.Scenery.DrawOrder) Frame.Order.push_back({Polygon, EFieldDrawKind::Scenery});
		}

		/** Another character whose sprite stands at (X, Y) of the view space, 1000 ahead. */
		void AddSprite(int32 X, int32 Y)
		{
			Frame.Characters.emplace_back().BlendKey = static_cast<uint32>(Frame.Characters.size());
			SpriteAt = {X, Y, 1000};
		}

		/** A part of the last sprite, a whole cell of 4 x 8 texels, eight units each, Across units from the sprite's place. */
		FSpriteQuad& AddPart(int16 Across)
		{
			FFieldCharacterQuad& Entry = Frame.Quads.emplace_back();
			Entry.Character = static_cast<uint16>(Frame.Characters.size() - 1);
			FSpriteQuad& Quad = Entry.Quad;
			Quad.Matrix = FGteMatrix::Identity();
			Quad.Matrix.T = SpriteAt;
			const int16 Right = static_cast<int16>(Across + 32);
			Quad.Corners = {{{Across, 0, 0}, {Right, 0, 0}, {Across, 64, 0}, {Right, 64, 0}}};
			Quad.U1 = 4;
			Quad.V1 = 8;
			Quad.CellV1 = 8;
			Quad.ColorCode = 0x2D808080;
			Quad.OtIndex = 60;
			Frame.Order.push_back({static_cast<uint32>(Frame.Quads.size() - 1), EFieldDrawKind::Character});
			return Quad;
		}

		FFieldScene Scene;
		FFieldFrame Frame;
		std::array<int32, 3> SpriteAt{};
	};
}
