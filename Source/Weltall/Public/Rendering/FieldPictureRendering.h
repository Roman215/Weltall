#pragma once

#include "CoreMinimal.h"
#include "RenderGraphFwd.h"
#include "Scene/FieldPictureDraw.h"

/** Four of the core's floats as the shaders take them. */
inline FVector4f ToVector(const Weltall::FFloat4& Values)
{
	return FVector4f(Values.X, Values.Y, Values.Z, Values.W);
}

/** Adds a pass drawing Source over Output as Picture says (FieldPicture.usf). */
WELTALL_API void AddFieldPicturePass(FRDGBuilder& GraphBuilder, FRDGTextureRef Source, FRDGTextureRef Output, const Weltall::FFieldPictureDraw& Picture);
