// The textures TextureReplacements.ush reads, after the three a shader has of its own (FReplacementTextures::Bindings).

#pragma once

SDL_PIXEL_TEXTURE(uint4, ReplacementViews, 3);
SDL_PIXEL_TEXTURE(uint, ReplacementRegionMaps, 4);
SDL_PIXEL_TEXTURE(uint4, ReplacementRegions, 5);
SDL_PIXEL_TEXTURE(uint, ReplacementPalettes, 6);
SDL_PIXEL_TEXTURE(float4, ReplacementAtlas, 7);
SDL_PIXEL_TEXTURE(float4, ReplacementSurfaces, 8);
