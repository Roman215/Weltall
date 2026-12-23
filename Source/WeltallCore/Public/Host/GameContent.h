#pragma once

#include "Foundation/Report.h"
#include "Foundation/Result.h"
#include "Foundation/Types.h"
#include "Story/StoryPacks.h"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall
{
	enum class EExampleScenesCopy : uint8;

	/** The port's own content as the program was given it: files beside it, or inside an app's package, where only the host's own reach. */
	class IGameContent
	{
	public:
		virtual ~IGameContent() = default;
		/** The files in Folder and the folders in it by their paths from it ("disc2/bledavik.txt"), in any order; hidden ones may be among them. */
		virtual std::vector<std::string> Files(std::string_view Folder) const = 0;
		/** The file at Path ("Story/additions/rps_helper.txt"); an error where it cannot be read. */
		virtual TResult<std::vector<uint8>> Read(std::string_view Path) const = 0;
	};

	/** The content as plain files in a folder. */
	class FContentFolder final : public IGameContent
	{
	public:
		explicit FContentFolder(std::filesystem::path InRoot) : Root(std::move(InRoot)) {}
		WELTALLCORE_API std::vector<std::string> Files(std::string_view Folder) const override;
		WELTALLCORE_API TResult<std::vector<uint8>> Read(std::string_view Path) const override;

	private:
		std::filesystem::path Root;
	};

	/**
	 * The port's story documents, in Content's folder Story: a folder of packs, each a folder of text documents, read in
	 * their names' order, hidden ones left out.
	 */
	WELTALLCORE_API TResult<FStoryPacks> ReadStory(const IGameContent& Content);

	/** Whether Content has the example scenes (its folder Examples: a mod's mod.txt and disc2 folder). */
	WELTALLCORE_API bool HasExampleScenes(const IGameContent& Content);

	/**
	 * Copies the example scenes into Mods as the expansion of its folder ExamplesFolder, replacing a copy there only with
	 * bReplace (the player may have changed it).
	 */
	WELTALLCORE_API EExampleScenesCopy CopyExampleScenes(const IGameContent& Content, const std::filesystem::path& Mods, bool bReplace, const FReportLine& Report);
}
