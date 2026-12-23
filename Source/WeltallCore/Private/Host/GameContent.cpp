#include "Host/GameContent.h"

#include "Foundation/HiddenFiles.h"
#include "Foundation/PathText.h"
#include "Foundation/WholeFiles.h"
#include "Menu/MenuProgram.h"
#include "Mods/ExpansionMods.h"

#include <algorithm>
#include <system_error>

namespace Weltall
{
	namespace
	{
		constexpr std::string_view StoryFolder = "Story";
		constexpr std::string_view ExampleScenes = "Examples";
		constexpr std::string_view ExamplesInfo = "mod.txt";

		std::string PathIn(std::string_view Folder, std::string_view File)
		{
			return std::string(Folder) + "/" + std::string(File);
		}

		/** The files of a folder of Content but hidden ones and those in hidden folders, in the order of their folders' names, then their own. */
		std::vector<std::filesystem::path> VisibleFiles(const IGameContent& Content, std::string_view Folder)
		{
			std::vector<std::filesystem::path> Files;
			for (const std::string& File : Content.Files(Folder))
			{
				std::filesystem::path Path = TextPath(File);
				if (std::none_of(Path.begin(), Path.end(), [](const std::filesystem::path& Part) { return IsHiddenFile(Part); }))
				{
					Files.push_back(std::move(Path));
				}
			}
			std::sort(Files.begin(), Files.end());
			return Files;
		}

		std::string ContentPath(const std::filesystem::path& Path)
		{
			const std::u8string Text = Path.generic_u8string();
			return std::string(Text.begin(), Text.end());
		}
	}

	std::vector<std::string> FContentFolder::Files(std::string_view Folder) const
	{
		const std::filesystem::path Within = Root / TextPath(Folder);
		std::vector<std::string> Found;
		std::error_code Error;
		for (std::filesystem::recursive_directory_iterator Entry(Within, Error), End; !Error && Entry != End; Entry.increment(Error))
		{
			std::error_code Kind;
			if (Entry->is_regular_file(Kind))
			{
				Found.push_back(ContentPath(Entry->path().lexically_relative(Within)));
			}
		}
		return Found;
	}

	TResult<std::vector<uint8>> FContentFolder::Read(std::string_view Path) const
	{
		const std::filesystem::path File = Root / TextPath(Path);
		auto Bytes = ReadWholeFile(File);
		if (!Bytes)
		{
			return Bytes.Error();
		}
		if (!*Bytes)
		{
			return MakeError(PathText(File) + " is not there");
		}
		return std::move(**Bytes);
	}

	TResult<FStoryPacks> ReadStory(const IGameContent& Content)
	{
		FStoryPacks Packs;
		for (const std::filesystem::path& File : VisibleFiles(Content, StoryFolder))
		{
			const std::string Pack = ContentPath(File.parent_path());
			if (Pack.empty() || File.parent_path().has_parent_path() || File.extension() != ".txt")
			{
				continue;
			}
			const auto Bytes = Content.Read(PathIn(StoryFolder, ContentPath(File)));
			if (!Bytes)
			{
				return MakeError(ContentPath(File) + " cannot be read: " + Bytes.Error().Message);
			}
			const std::string_view Text(reinterpret_cast<const char*>(Bytes->data()), Bytes->size());
			if (std::optional<FError> Error = Packs.Add(Pack, ContentPath(File.filename()), Text))
			{
				return std::move(*Error);
			}
		}
		return Packs;
	}

	bool HasExampleScenes(const IGameContent& Content)
	{
		return Content.Read(PathIn(ExampleScenes, ExamplesInfo)).HasValue();
	}

	EExampleScenesCopy CopyExampleScenes(const IGameContent& Content, const std::filesystem::path& Mods, bool bReplace, const FReportLine& Report)
	{
		const auto Tell = [&Report](EReport Kind, const std::string& Line)
		{
			if (Report)
			{
				Report(Kind, Line);
			}
		};
		const std::filesystem::path Target = Mods / TextPath(ExamplesFolder);
		std::error_code Error;
		if (std::filesystem::is_directory(Target, Error))
		{
			if (!bReplace)
			{
				return EExampleScenesCopy::AlreadyThere;
			}
			std::filesystem::remove_all(Target, Error);
			if (Error)
			{
				Tell(EReport::Warning, "The example scenes' copy in " + PathText(Target) + " cannot be removed to replace it: " + Error.message());
				return EExampleScenesCopy::Failed;
			}
		}
		const std::vector<std::filesystem::path> Files = VisibleFiles(Content, ExampleScenes);
		if (Files.empty())
		{
			Tell(EReport::Warning, "The game has no example scenes to copy");
			return EExampleScenesCopy::Failed;
		}
		for (const std::filesystem::path& File : Files)
		{
			const auto Bytes = Content.Read(PathIn(ExampleScenes, ContentPath(File)));
			const std::optional<FError> Failed = Bytes ? ReplaceWholeFile(Target / File, *Bytes) : std::optional<FError>(Bytes.Error());
			if (Failed)
			{
				Tell(EReport::Warning, "The example scenes cannot be copied: " + Failed->Message);
				return EExampleScenesCopy::Failed;
			}
		}
		Tell(EReport::Note, "The example scenes copied into " + PathText(Target) + ": " + std::to_string(Files.size()) + " files, played from the next start");
		return EExampleScenesCopy::Copied;
	}
}
