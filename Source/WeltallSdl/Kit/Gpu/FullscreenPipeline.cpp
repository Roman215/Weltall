#include "Kit/Gpu/FullscreenPipeline.h"

#include "FullscreenMainVS.h"

namespace SdlKit
{
	FGpuPipeline MakeFullscreenPipeline(SDL_GPUDevice* Device, const FShaderCode& PixelShader, const FShaderBindings& PixelBindings, SDL_GPUTextureFormat Format,
		const SDL_GPUColorTargetBlendState& Blend)
	{
		const FGpuShader Vertex(Device, CreateShader(Device, {FullscreenMainVSSpirv, FullscreenMainVSMsl, "MainVS"}, SDL_GPU_SHADERSTAGE_VERTEX, {}));
		const FGpuShader Pixel(Device, CreateShader(Device, PixelShader, SDL_GPU_SHADERSTAGE_FRAGMENT, PixelBindings));
		if (!Vertex || !Pixel)
		{
			return {};
		}
		SDL_GPUColorTargetDescription Target{};
		Target.format = Format;
		Target.blend_state = Blend;
		SDL_GPUGraphicsPipelineCreateInfo Info{};
		Info.vertex_shader = Vertex.Get();
		Info.fragment_shader = Pixel.Get();
		Info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		Info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		Info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		Info.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
		Info.target_info.color_target_descriptions = &Target;
		Info.target_info.num_color_targets = 1;
		return FGpuPipeline(Device, SDL_CreateGPUGraphicsPipeline(Device, &Info));
	}
}
