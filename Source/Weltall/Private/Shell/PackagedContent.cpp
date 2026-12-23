#include "Shell/PackagedContent.h"

#include "CoreMinimal.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
	class FPackagedContent final : public Weltall::IGameContent
	{
	public:
		std::vector<std::string> Files(std::string_view Folder) const override
		{
			std::vector<std::string> Found;
			AddFiles(PathOf(Folder), FString(), Found);
			return Found;
		}

		Weltall::TResult<std::vector<Weltall::uint8>> Read(std::string_view Path) const override
		{
			TArray<uint8> Bytes;
			if (!FFileHelper::LoadFileToArray(Bytes, *PathOf(Path), FILEREAD_Silent))
			{
				return Weltall::MakeError(std::string(Path) + " cannot be read");
			}
			return std::vector<Weltall::uint8>(Bytes.GetData(), Bytes.GetData() + Bytes.Num());
		}

	private:
		static FString PathOf(std::string_view Path)
		{
			return FPaths::ProjectContentDir() / UTF8_TO_TCHAR(std::string(Path).c_str());
		}

		static void AddFiles(const FString& Root, const FString& Relative, std::vector<std::string>& Found)
		{
			for (const bool bFolders : {false, true})
			{
				TArray<FString> Names;
				IFileManager::Get().FindFiles(Names, *(Root / Relative / TEXT("*")), !bFolders, bFolders);
				for (const FString& Name : Names)
				{
					const FString Path = Relative.IsEmpty() ? Name : Relative / Name;
					if (bFolders)
					{
						AddFiles(Root, Path, Found);
					}
					else
					{
						Found.emplace_back(TCHAR_TO_UTF8(*Path));
					}
				}
			}
		}
	};
}

const Weltall::IGameContent& PackagedContent()
{
	static const FPackagedContent Content;
	return Content;
}
