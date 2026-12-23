// How the shaders' resources are declared for SDL's GPU API (SDL_CreateGPUShader): a stage's textures, each sharing a slot
// with its sampler, come first in its space and the buffers it reads after them; its uniforms have the space after.

#pragma once

// The engine's name for it, which the shared rules use.
#define LOOP [loop]

#define SDL_PIXEL_TEXTURE(Texel, Name, Slot) \
	[[vk::combinedImageSampler]] [[vk::binding(Slot, 2)]] Texture2D<Texel> Name : register(t##Slot, space2); \
	[[vk::combinedImageSampler]] [[vk::binding(Slot, 2)]] SamplerState Name##Sampler : register(s##Slot, space2)

// The Slot-th buffer a vertex shader without textures reads, and a pixel shader with Textures of them. Metal numbers buffers
// apart from textures, the uniforms' first: its shaders are compiled with SDL_FOR_METAL, their buffers in a space of their
// own, whose numbers they keep there.
#if SDL_FOR_METAL
#define SDL_VERTEX_BUFFER(Element, Name, Slot) [[vk::binding(Slot + 1, 4)]] StructuredBuffer<Element> Name
#define SDL_PIXEL_BUFFER(Element, Name, Slot, Textures) [[vk::binding(Slot + 1, 4)]] StructuredBuffer<Element> Name
#else
#define SDL_VERTEX_BUFFER(Element, Name, Slot) [[vk::binding(Slot, 0)]] StructuredBuffer<Element> Name
#define SDL_PIXEL_BUFFER(Element, Name, Slot, Textures) [[vk::binding(Textures + Slot, 2)]] StructuredBuffer<Element> Name
#endif
