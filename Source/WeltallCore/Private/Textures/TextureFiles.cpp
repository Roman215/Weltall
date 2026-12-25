#include "Textures/TextureFiles.h"

#include "Foundation/AssetKey.h"
#include "Foundation/FileByteSource.h"
#include "Foundation/PathText.h"
#include "Textures/TexturePngFiles.h"

#include <algorithm>
#include <fstream>
#include <system_error>
#include <tuple>
#include <utility>

namespace Weltall
{
	namespace
	{
		/** A file of the folder on disk: its path from the folder, and the one it is sorted by, whatever the case of its letters. */
		struct FListedTexture
		{
			std::string Sorted;
			std::string Within;
		};

		std::string LowerAscii(std::string_view Text)
		{
			std::string Lower(Text);
			std::ranges::transform(Lower, Lower.begin(), [](char Character) { return Character >= 'A' && Character <= 'Z' ? static_cast<char>(Character - 'A' + 'a') : Character; });
			return Lower;
		}

		/** Whether a path from the textures folder, or from an archive's top, is one the player gives the game. */
		bool IsGivenTexture(std::string_view Within)
		{
			return !Within.starts_with('.') && Within.find("/.") == std::string_view::npos && !Within.starts_with("__MACOSX/");
		}

		bool IsLinkedFolder(const std::filesystem::directory_entry& Entry)
		{
			std::error_code Error;
			// A junction, which is a kind of its own to the library, or a symbolic link.
			const std::filesystem::file_type Type = Entry.symlink_status(Error).type();
			return !Error && Type != std::filesystem::file_type::directory;
		}

		void ListTextureFolder(const std::filesystem::path& Folder, const std::string& Within, const FReportLine& Report, std::vector<FListedTexture>& Files)
		{
			std::error_code Error;
			for (std::filesystem::directory_iterator Entry(Folder, std::filesystem::directory_options::skip_permission_denied, Error), End; !Error && Entry != End; Entry.increment(Error))
			{
				const std::string Name = PathText(Entry->path().filename());
				const std::string Path = Within.empty() ? Name : Within + "/" + Name;
				std::error_code Unknown;
				if (!Entry->is_directory(Unknown))
				{
					Files.push_back({LowerAscii(Path), Path});
					continue;
				}
				if (!IsGivenTexture(Path) || (Within.empty() && LowerAscii(Name) == TextureOriginalsFolder))
				{
					continue;
				}
				if (IsLinkedFolder(*Entry))
				{
					Report(EReport::Warning, "Textures in a linked folder are not read (copy the folder instead): " + PathText(Entry->path()));
					continue;
				}
				ListTextureFolder(Entry->path(), Path, Report, Files);
			}
		}

		/** The zip a file of the textures folder is, or the one a link there stands for. */
		TResult<std::unique_ptr<IByteSource>> OpenTextureArchive(const std::filesystem::path& File, bool bLink, const FOpenLinkedPack& OpenLinked)
		{
			if (!bLink)
			{
				auto Source = FFileByteSource::Open(File);
				return Source ? TResult<std::unique_ptr<IByteSource>>(std::move(*Source)) : TResult<std::unique_ptr<IByteSource>>(Source.Error());
			}
			const std::optional<FLinkedTexturePack> Link = ReadLinkedPack(File);
			if (!Link)
			{
				return MakeError("its link is damaged");
			}
			return OpenLinked ? OpenLinked(Link->Address) : TResult<std::unique_ptr<IByteSource>>(MakeError("a link made on another device"));
		}

		/** The files of the archive Path, which File is or links to. */
		void TakeTextureArchive(const std::filesystem::path& File, std::filesystem::path Path, const std::string& Within, const std::filesystem::path& Root,
			const FOpenLinkedPack& OpenLinked, const FReportLine& Report, const std::function<void(FFoundTextureFile&&)>& Take)
		{
			if (!IsSafeTexturePath(File, Root))
			{
				Report(EReport::Warning, "Texture pack inside a linked folder, which is not read (copy the folder instead): " + PathText(Path));
				return;
			}
			auto Source = OpenTextureArchive(File, File != Path, OpenLinked);
			auto Zip = Source ? FZipArchive::Open(std::move(*Source)) : TResult<std::shared_ptr<const FZipArchive>>(Source.Error());
			if (!Zip)
			{
				Report(EReport::Warning, "Cannot read texture pack " + PathText(Path) + ": " + Zip.Error().Message);
				return;
			}
			const auto Archive = std::make_shared<const FTextureArchive>(FTextureArchive{std::move(Path), std::move(*Zip)});
			for (std::size_t Entry = 0; Entry < Archive->Zip->Num(); ++Entry)
			{
				const std::string_view Name = Archive->Zip->Name(Entry);
				const std::size_t Folder = TextureOriginalsFolder.size();
				const bool bOriginal = Name.size() > Folder && Name[Folder] == '/' && LowerAscii(Name.substr(0, Folder)) == TextureOriginalsFolder;
				if (bOriginal || !IsGivenTexture(Name))
				{
					continue;
				}
				std::string From;
				From.reserve(Within.size() + 1 + Name.size());
				From.append(Within).append("/").append(Name);
				Take({{std::filesystem::path(), Archive, static_cast<uint32>(Entry)}, std::move(From)});
			}
		}
	}

	std::string FTextureFile::Name() const
	{
		return Archive ? PathText(Archive->Path) + "/" + std::string(Archive->Zip->Name(Entry)) : PathText(Path);
	}

	std::optional<FTextureFile> FTextureFile::Beside(std::string_view Relative) const
	{
		if (!Archive)
		{
			return FTextureFile{(Path.parent_path() / TextPath(Relative)).lexically_normal(), nullptr, 0};
		}
		const auto Above = [](std::string_view Within)
		{
			const std::size_t Folder = Within.rfind('/');
			return Within.substr(0, Folder == std::string_view::npos ? 0 : Folder);
		};
		std::string_view Folder = Above(Archive->Zip->Name(Entry));
		std::string_view Below = Relative;
		for (; Below.starts_with("../"); Below.remove_prefix(3))
		{
			Folder = Above(Folder);
		}
		const auto Found = Archive->Zip->Find(std::string(Folder).append(Folder.empty() ? "" : "/").append(Below));
		return Found ? std::optional(FTextureFile{std::filesystem::path(), Archive, static_cast<uint32>(*Found)}) : std::nullopt;
	}

	bool FTextureFile::Exists() const
	{
		std::error_code Error;
		return Archive || std::filesystem::is_regular_file(Path, Error);
	}

	std::optional<std::vector<uint8>> FTextureFile::Read(const std::filesystem::path& Root, int64 MostBytes, const FReportLine& Report) const
	{
		if (Archive)
		{
			if (auto Bytes = Archive->Zip->Read(Entry, static_cast<uint64>(MostBytes)); Bytes && !Bytes->empty())
			{
				return Bytes;
			}
			Report(EReport::Warning, "Cannot read texture replacement: " + Name());
			return std::nullopt;
		}
		if (!IsSafeTexturePath(Path, Root))
		{
			Report(EReport::Warning, "Texture replacement inside a linked folder, which is not read (copy the folder instead): " + Name());
			return std::nullopt;
		}
		std::error_code Error;
		const std::uintmax_t Size = std::filesystem::file_size(Path, Error);
		if (!Error && Size > 0 && Size <= static_cast<std::uintmax_t>(MostBytes))
		{
			std::vector<uint8> Bytes(static_cast<std::size_t>(Size));
			std::ifstream Stream(Path, std::ios::binary);
			if (Stream.read(reinterpret_cast<char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size())))
			{
				return Bytes;
			}
		}
		Report(EReport::Warning, "Cannot read texture replacement: " + Name());
		return std::nullopt;
	}

	void FindTextureFiles(const std::filesystem::path& Folder, const std::filesystem::path& Root, const FOpenLinkedPack& OpenLinked,
		const FReportLine& Report, const std::function<void(FFoundTextureFile&&)>& Take)
	{
		std::vector<FListedTexture> Files;
		ListTextureFolder(Folder, {}, Report, Files);
		std::ranges::sort(Files, [](const FListedTexture& A, const FListedTexture& B) { return std::tie(A.Sorted, A.Within) < std::tie(B.Sorted, B.Within); });
		for (FListedTexture& File : Files)
		{
			if (!IsGivenTexture(File.Within))
			{
				continue;
			}
			std::filesystem::path Path = Folder / TextPath(File.Within);
			const bool bLink = File.Sorted.ends_with(LinkedPackExtension);
			if (bLink || File.Sorted.ends_with(".zip"))
			{
				const std::string Archive = bLink ? File.Within.substr(0, File.Within.size() - LinkedPackExtension.size()) + ".zip" : File.Within;
				TakeTextureArchive(Path, Folder / TextPath(Archive), Archive, Root, OpenLinked, Report, Take);
				continue;
			}
			Take({{std::move(Path), nullptr, 0}, std::move(File.Within)});
		}
	}

	std::vector<uint64> TextureKeysBelow(const std::filesystem::path& Folder)
	{
		std::vector<uint64> Keys;
		std::error_code Error;
		for (std::filesystem::recursive_directory_iterator Entry(Folder, std::filesystem::directory_options::skip_permission_denied, Error), End; !Error && Entry != End; Entry.increment(Error))
		{
			const std::filesystem::path& File = Entry->path();
			const std::optional<uint64> Key = LowerAscii(PathText(File.extension())) == ".png" ? AssetKeyOfName(PathText(File.stem())) : std::nullopt;
			if (Key)
			{
				Keys.push_back(*Key);
			}
		}
		return Keys;
	}
}
