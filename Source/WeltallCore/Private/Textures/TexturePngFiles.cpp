#include "Textures/TexturePngFiles.h"

#include "Foundation/PathText.h"
#include "Graphics/Png.h"

#include <fstream>
#include <system_error>
#include <vector>

namespace Weltall
{
	namespace
	{
		bool IsLink(const std::filesystem::path& Path)
		{
			std::error_code Error;
			return std::filesystem::is_symlink(std::filesystem::symlink_status(Path, Error));
		}
	}

	bool IsSafeTexturePath(const std::filesystem::path& File, const std::filesystem::path& Root)
	{
		std::error_code Error;
		std::filesystem::path Requested = std::filesystem::absolute(File, Error).lexically_normal();
		if (Error || Root.empty())
		{
			return false;
		}
		if (!Requested.has_filename())
		{
			Requested = Requested.parent_path();
		}
		const std::filesystem::path Current = std::filesystem::weakly_canonical(Root, Error);
		if (Error || Current != Root)
		{
			return false;
		}
		const std::filesystem::path Target = std::filesystem::weakly_canonical(Requested, Error);
		if (Error)
		{
			return false;
		}
		const std::filesystem::path Relative = Target.lexically_relative(Root);
		if (Relative.empty() || Relative.is_absolute() || *Relative.begin() == "..")
		{
			return false;
		}
		if (Relative == ".")
		{
			return true;
		}
		// Root may be reached through links (a drive's alias, a linked home folder); nothing below it may be one. Those are
		// the requested path's last parts, as many as the target lies below Root.
		std::filesystem::path Part = Requested;
		for (auto Below = Relative.begin(); Below != Relative.end(); ++Below, Part = Part.parent_path())
		{
			const std::filesystem::file_status Status = std::filesystem::symlink_status(Part, Error);
			if (Error == std::errc::no_such_file_or_directory)
			{
				Error.clear();
				continue;
			}
			if (Error || std::filesystem::is_symlink(Status))
			{
				return false;
			}
		}
		return true;
	}

	std::filesystem::path CanonicalTextureRoot(const std::filesystem::path& Root)
	{
		std::error_code Error;
		std::filesystem::path Canonical = std::filesystem::weakly_canonical(Root, Error);
		return Error ? std::filesystem::path() : Canonical;
	}

	bool MakeTextureFolder(const std::filesystem::path& Folder)
	{
		std::error_code Error;
		std::filesystem::create_directories(Folder, Error);
		return std::filesystem::is_directory(Folder, Error);
	}

	bool PublishTextureFile(const std::filesystem::path& File, const std::filesystem::path& Partial, std::span<const uint8> Bytes, bool bReplace)
	{
		std::ofstream Stream(Partial, std::ios::binary | std::ios::trunc);
		Stream.write(reinterpret_cast<const char*>(Bytes.data()), static_cast<std::streamsize>(Bytes.size()));
		Stream.close();
		std::error_code Error;
		if (Stream.good() && (bReplace || !std::filesystem::exists(File, Error)))
		{
			std::filesystem::rename(Partial, File, Error);
			if (!Error)
			{
				return true;
			}
		}
		std::filesystem::remove(Partial, Error);
		return false;
	}

	bool WriteTextureList(const std::filesystem::path& File, const std::filesystem::path& Root, std::string_view Text)
	{
		std::filesystem::path Partial = File;
		Partial += ".partial";
		return IsSafeTexturePath(File, Root) && IsSafeTexturePath(Partial, Root) &&
			PublishTextureFile(File, Partial, {reinterpret_cast<const uint8*>(Text.data()), Text.size()}, true);
	}

	bool WriteTexturePng(const std::filesystem::path& File, const std::filesystem::path& Root, std::span<const uint8> Rgba, int32 Width, int32 Height,
		const FReportLine& Report, bool bFolderSafe)
	{
		std::filesystem::path Partial = File;
		Partial += ".partial";
		if (!bFolderSafe && !MakeTextureFolder(File.parent_path()))
		{
			Report(EReport::Warning, "Cannot create texture folder: " + PathText(File.parent_path()));
			return false;
		}
		if (bFolderSafe ? IsLink(File) || IsLink(Partial) : !IsSafeTexturePath(File, Root) || !IsSafeTexturePath(Partial, Root))
		{
			Report(EReport::Warning, "Texture path contains a link or leaves its assets folder: " + PathText(File));
			return false;
		}
		std::error_code Error;
		if (std::filesystem::exists(File, Error))
		{
			return true;
		}
		if (!PublishTextureFile(File, Partial, WritePng(Rgba, Width, Height), false))
		{
			if (std::filesystem::exists(File, Error))
			{
				return true;
			}
			Report(EReport::Warning, "Cannot write texture: " + PathText(File));
			return false;
		}
		return true;
	}
}
