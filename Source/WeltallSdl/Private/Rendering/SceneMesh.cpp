#include "Rendering/SceneMesh.h"

#include "Kit/Gpu/GpuBuffers.h"

#include <span>
#include <utility>

namespace Weltall::Sdl
{
	namespace
	{
		/** The shaders read the buffer whatever the mesh holds: of nothing, one element of zeroes. */
		template <typename TElement>
		SdlKit::FGpuBuffer Filled(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy, SDL_GPUBufferUsageFlags Usage, std::span<const TElement> Elements)
		{
			static const TElement Nothing{};
			return SdlKit::MakeFilledBuffer(Device, Copy, Usage, std::as_bytes(Elements.empty() ? std::span(&Nothing, 1) : Elements));
		}
	}

	FSceneMesh::FSceneMesh(FFieldSceneMesh InMesh) : Kept(std::move(InMesh))
	{
	}

	FSceneMesh::~FSceneMesh() = default;

	void FSceneMesh::Upload(SDL_GPUDevice* Device, SDL_GPUCopyPass* Copy) const
	{
		if (!std::exchange(bSent, true))
		{
			CornerBuffer = Filled(Device, Copy, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, Kept.CornerList());
			PolygonBuffer = Filled(Device, Copy, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, Kept.States());
		}
	}
}
