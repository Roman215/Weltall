#include "Textures/SurfacePacks.h"

#include "Foundation/AssetKey.h"
#include "Foundation/Sha1.h"
#include "Graphics/TextureRegion.h"
#include "Textures/BeetleTexturePacks.h"

#include <string>

namespace Weltall
{
	namespace
	{
		constexpr int64 MostSurfaceIndexBytes = 64LL * 1024 * 1024;
		/** The pages remembered, past which all are worked out again. */
		constexpr std::size_t KeptPages = 4096;

		/** The path from a pack's folder of this name ("xhd_ground/") on, where it leads through one and to an index. */
		std::string_view IndexBelow(std::string_view Folder, std::string_view Within)
		{
			const std::size_t At = Within.find(Folder);
			const bool bBelow = At != std::string_view::npos && (At == 0 || Within[At - 1] == '/') && Within.ends_with("/index.txt");
			return bBelow ? Within.substr(At + Folder.size()) : std::string_view();
		}
	}

	FSurfacePacks::FSurfacePacks(FReportLine InReport) : Report(std::move(InReport)) {}

	bool FSurfacePacks::IsIndex(std::string_view Within)
	{
		return !IndexBelow("xhd_ground/", Within).empty();
	}

	std::optional<uint64> FSurfacePacks::GroundOfIndex(std::string_view Within)
	{
		const std::string_view Below = IndexBelow("xhd_world/", Within);
		return AssetKeyOfName(Below.substr(0, Below.find('/')));
	}

	void FSurfacePacks::Empty()
	{
		Listed = {};
		Grounds.clear();
		Files.clear();
		Keys.clear();
		Pages.clear();
	}

	const FWorldMapGroundPictures* FSurfacePacks::Ground(uint64 Name, int32 BlocksX, int32 BlocksZ, const std::filesystem::path& Root)
	{
		const auto Found = Grounds.find(Name);
		if (Found == Grounds.end())
		{
			return nullptr;
		}
		FGround& Known = Found->second;
		if (!Known.bRead)
		{
			Known.bRead = true;
			const std::optional<std::vector<uint8>> Lines = Known.Index.Read(Root, MostSurfaceIndexBytes, Report);
			if (!Lines)
			{
				return nullptr;
			}
			auto Read = FWorldMapGroundPictures::Read({reinterpret_cast<const char*>(Lines->data()), Lines->size()}, BlocksX, BlocksZ, static_cast<uint32>(Files.size()));
			if (!Read)
			{
				Report(EReport::Warning, "Texture pack's ground, " + Known.Index.Name() + ": " + Read.Error().Message);
				return nullptr;
			}
			// The index names its pictures from the folder of all the grounds, and those kept as BC7 by the PNGs they were made from.
			for (const std::string& File : Read->Files())
			{
				Files.push_back(Known.Index.Beside("../" + File.substr(0, File.rfind('.')) + ".bc7"));
			}
			Known.Pictures = std::make_shared<const FWorldMapGroundPictures>(std::move(*Read));
		}
		return Known.Pictures.get();
	}

	void FSurfacePacks::Add(const FTextureFile& Index, const std::filesystem::path& Root)
	{
		const std::optional<std::vector<uint8>> Lines = Index.Read(Root, MostSurfaceIndexBytes, Report);
		if (!Lines)
		{
			return;
		}
		if (const auto Taken = Listed.Add({reinterpret_cast<const char*>(Lines->data()), Lines->size()}); !Taken)
		{
			Report(EReport::Warning, "Texture pack's surfaces, " + Index.Name() + ": " + Taken.Error().Message);
		}
		for (uint32 Number = static_cast<uint32>(Files.size()); Number < Listed.FileCount(); ++Number)
		{
			Files.push_back(Index.Beside(Listed.File(Number)));
		}
	}

	uint64 FSurfacePacks::KeyOf(uint32 Number)
	{
		Keys.resize(Files.size());
		if (Keys[Number] == 0)
		{
			const std::string Name = Files[Number]->Name();
			Keys[Number] = AssetKeyOfDigest(FSha1::Hash({reinterpret_cast<const uint8*>(Name.data()), Name.size()}));
		}
		return Keys[Number];
	}

	uint32 FSurfacePacks::PageState(const FVram& Vram, uint32 View, const FBeetleTexturePacks& Packs)
	{
		const auto Known = Pages.find(View);
		const bool bKnown = Known != Pages.end() && Known->second.Lineage == Vram.Lineage();
		// Asked for each polygon of a scene, while VRAM has mostly taken nothing since.
		if (bKnown && Known->second.Revision == Vram.Revision())
		{
			return Known->second.State;
		}
		const FTextureRegion Whole = WholeTextureView(View);
		const FPage Now{Vram.Lineage(), Vram.Revision(), TextureRegionRevision(Vram, Whole), TextureViewClutRevision(Vram, View), 0};
		if (bKnown && Known->second.Units == Now.Units && Known->second.Clut == Now.Clut)
		{
			Known->second.Revision = Now.Revision;
			return Known->second.State;
		}
		if (Pages.size() >= KeptPages)
		{
			Pages.clear();
		}
		FPage& Page = Pages[View];
		Page = Now;
		for (const FBeetleTexturePart& Part : BeetleTextureParts(Vram, Whole))
		{
			if (const std::optional<FBeetleTextureName> Name = Packs.NameOf(Part))
			{
				Page.State = AddPagePicture(Page.State, *Name, Part);
			}
		}
		return Page.State;
	}
}
