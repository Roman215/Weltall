#pragma once

#include "Display/DisplayDevice.h"
#include "Kit/Gpu/GpuResource.h"
#include "Scene/FieldSceneDraw.h"

namespace Weltall::Sdl
{
	/** A 3D scene's mesh and its buffers on the GPU, sent when a frame first draws it. */
	class FSceneMesh final : public IDisplaySceneMesh
	{
	public:
		explicit FSceneMesh(FFieldSceneMesh InMesh);
		~FSceneMesh() override;

		const FFieldSceneMesh& Mesh() const override { return Kept; }

		/** Sends the mesh, the first time. */
		void Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy) const;
		/** Null before it was sent, or where the GPU has no room. */
		SDL_GPUBuffer* Corners() const { return CornerBuffer.Get(); }
		SDL_GPUBuffer* Polygons() const { return PolygonBuffer.Get(); }

	private:
		const FFieldSceneMesh Kept;
		mutable SdlKit::FGpuBuffer CornerBuffer;
		mutable SdlKit::FGpuBuffer PolygonBuffer;
		mutable bool bSent = false;
	};
}
