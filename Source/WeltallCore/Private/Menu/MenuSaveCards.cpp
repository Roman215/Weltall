#include "Menu/MenuSaveCards.h"

#include "Game/SaveStore.h"
#include "Media/MemoryCard.h"
#include "Menu/MenuResources.h"
#include "Menu/MenuSaveHeader.h"

#include <algorithm>
#include <array>
#include <optional>
#include <string>

namespace Weltall
{
	namespace
	{
		/**
		 * Saves as a console's Japanese game writes them carry no number of their own: each whose place an earlier one
		 * has is given the first free one.
		 */
		void NumberSaves(std::vector<FOriginalSave>& Saves)
		{
			std::array<bool, FSaveStore::SlotsPerStore> Taken{};
			for (FOriginalSave& Save : Saves)
			{
				const std::size_t Own = static_cast<std::size_t>(Save.CardSlot());
				if (Own < Taken.size() && !Taken[Own])
				{
					Taken[Own] = true;
					continue;
				}
				const auto Free = std::ranges::find(Taken, false);
				if (Free != Taken.end())
				{
					*Free = true;
					Save.SetCardSlot(static_cast<int32>(Free - Taken.begin()));
				}
			}
		}
	}

	TResult<std::vector<uint8>> ExportStoreCard(const FSaveStore& Saves, int32 Store, const FMenuResources& Resources)
	{
		if (Store < 0 || Store >= FSaveStore::StoreCount)
		{
			return MakeError("there is no save store " + std::to_string(Store));
		}
		std::vector<FCardSave> Files;
		for (int32 Slot = 0; Slot < FSaveStore::SlotsPerStore; ++Slot)
		{
			TResult<std::optional<FOriginalSave>> Save = Saves.Read(Store * FSaveStore::SlotsPerStore + Slot);
			if (!Save)
			{
				return Save.Error();
			}
			if (!*Save)
			{
				continue;
			}
			const std::span<const uint8> Data = (*Save)->Data();
			const std::array<uint8, SaveHeaderSize> Header = MenuSaveHeader(Resources, Slot, Data);
			FCardSave& File = Files.emplace_back();
			File.FileName = FOriginalSave::FileName(Resources.IsJapanese(), Slot, (*Save)->PlayTime());
			File.Blocks.assign(Header.begin(), Header.end());
			File.Blocks.insert(File.Blocks.end(), Data.begin(), Data.end());
		}
		return WriteMemoryCardImage(Files);
	}

	TResult<std::vector<FOriginalSave>> ReadCardImageSaves(std::span<const uint8> File, bool bJapanese)
	{
		TResult<std::vector<FCardSave>> Files = ReadMemoryCardImage(File);
		if (!Files)
		{
			return Files.Error();
		}
		std::vector<FOriginalSave> Saves;
		for (const FCardSave& Each : *Files)
		{
			if (TResult<FOriginalSave> Save = FOriginalSave::FromCard(Each, bJapanese))
			{
				Saves.push_back(std::move(*Save));
			}
		}
		if (bJapanese)
		{
			NumberSaves(Saves);
		}
		return Saves;
	}
}
