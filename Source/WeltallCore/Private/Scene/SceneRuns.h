#pragma once

#include "Graphics/TexelKinds.h"
#include "Scene/FieldSceneDraw.h"

#include <optional>
#include <ranges>
#include <span>
#include <vector>

namespace Weltall
{
	/** Adds a stretch of the order to the runs, joined to the last when it continues it with the same state. */
	void AddSceneRun(std::vector<FFieldDrawRun>& Runs, const FFieldDrawRun& Run, bool bJoinable);

	/**
	 * The kinds of texel (TexelKinds) a textured polygon of this state draws, by what TexelKinds follows; Any where they are not
	 * known. MeshPolygon is its number in the scene's mesh, if it is one of that.
	 */
	uint8 SceneTexelKinds(const FFieldScenePolygonState& State, const FFieldSceneDraw& Draw, FTexelKindCache& TexelKinds,
		uint32 MeshPolygon = FTexelKindCache::NoPolygon);

	/**
	 * Adds a prepass's polygons, by Add(Item, State, whether it is whole), State being what StateOf gives for an item of it and
	 * nothing for another. They come in their order, but neighbours of one state, whose order changes nothing of the depth and the
	 * marks they leave, in the cheapest: the whole ones (IsWhole) first, which read no texel, and so fewer runs hold them all, then
	 * the others with the last, nearest ones first, which spare the GPU the texels of those they hide.
	 */
	template <typename TItem, typename TStateOf, typename TIsWhole, typename TAdd>
	void AddScenePrepass(std::span<const TItem> Items, const TStateOf& StateOf, const TIsWhole& IsWhole, const TAdd& Add)
	{
		std::vector<const TItem*> Waiting;
		decltype(StateOf(Items.front())) Current;
		const auto AddWaiting = [&Waiting, &Current, &Add]
		{
			for (const TItem* Item : std::views::reverse(Waiting))
			{
				Add(*Item, *Current, false);
			}
			Waiting.clear();
		};
		for (const TItem& Item : Items)
		{
			const auto State = StateOf(Item);
			if (!State)
			{
				continue;
			}
			if (Current != State)
			{
				AddWaiting();
				Current = State;
			}
			if (IsWhole(Item))
			{
				Add(Item, *Current, true);
			}
			else
			{
				Waiting.push_back(&Item);
			}
		}
		AddWaiting();
	}
}
