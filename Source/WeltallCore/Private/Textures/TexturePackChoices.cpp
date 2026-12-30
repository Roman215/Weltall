#include "Textures/TexturePackChoices.h"

#include "Foundation/PathText.h"
#include "Textures/LinkedTexturePack.h"
#include "Textures/TextureFiles.h"

#include <algorithm>

namespace Weltall
{
	namespace
	{
		constexpr std::string_view ZipEnding = ".zip";
		constexpr char Separator = '|';

		char Lower(char Letter)
		{
			return Letter >= 'A' && Letter <= 'Z' ? static_cast<char>(Letter - 'A' + 'a') : Letter;
		}

		bool SameName(std::string_view A, std::string_view B)
		{
			return std::ranges::equal(A, B, [](char X, char Y) { return Lower(X) == Lower(Y); });
		}

		std::string_view Trimmed(std::string_view Text)
		{
			const std::size_t First = Text.find_first_not_of(" \t");
			if (First == std::string_view::npos)
			{
				return {};
			}
			return Text.substr(First, Text.find_last_not_of(" \t") - First + 1);
		}
	}

	std::string_view TexturePackOf(std::string_view Within)
	{
		const std::size_t Slash = Within.find('/');
		if (Slash == std::string_view::npos)
		{
			return {};
		}
		std::string_view Top = Within.substr(0, Slash);
		if (Top.size() > ZipEnding.size() && SameName(Top.substr(Top.size() - ZipEnding.size()), ZipEnding))
		{
			Top.remove_suffix(ZipEnding.size());
		}
		return Top;
	}

	std::vector<std::string> ReadPackNames(std::string_view Text)
	{
		std::vector<std::string> Names;
		while (!Text.empty())
		{
			const std::size_t End = std::min(Text.find(Separator), Text.size());
			const std::string_view Name = Trimmed(Text.substr(0, End));
			if (!Name.empty())
			{
				Names.emplace_back(Name);
			}
			Text.remove_prefix(std::min(End + 1, Text.size()));
		}
		return Names;
	}

	std::string WritePackNames(std::span<const std::string> Names)
	{
		std::string Text;
		for (const std::string& Name : Names)
		{
			if (!Text.empty())
			{
				Text += " | ";
			}
			Text += Name;
		}
		return Text;
	}

	bool HasPackName(std::span<const std::string> Names, std::string_view Name)
	{
		return std::ranges::any_of(Names, [Name](const std::string& Listed) { return SameName(Listed, Name); });
	}

	std::vector<std::string> SwitchPackName(std::vector<std::string> Names, std::string_view Name)
	{
		if (HasPackName(Names, Name))
		{
			std::erase_if(Names, [Name](const std::string& Listed) { return SameName(Listed, Name); });
		}
		else
		{
			Names.emplace_back(Name);
		}
		return Names;
	}

	std::vector<std::string> TexturePacksIn(const std::filesystem::path& Folder)
	{
		std::vector<std::string> Packs;
		std::error_code Error;
		for (std::filesystem::directory_iterator Entry(Folder, Error), End; !Error && Entry != End; Entry.increment(Error))
		{
			std::string Name = PathText(Entry->path().filename());
			if (Name.empty() || Name.front() == '.')
			{
				continue;
			}
			std::error_code Kind;
			if (Entry->is_directory(Kind))
			{
				if (SameName(Name, TextureOriginalsFolder))
				{
					continue;
				}
			}
			else if (Name.size() > LinkedPackExtension.size() && SameName(std::string_view(Name).substr(Name.size() - LinkedPackExtension.size()), LinkedPackExtension))
			{
				Name.resize(Name.size() - LinkedPackExtension.size() + ZipEnding.size());
			}
			else if (!(Name.size() > ZipEnding.size() && SameName(std::string_view(Name).substr(Name.size() - ZipEnding.size()), ZipEnding)))
			{
				continue;
			}
			const std::string Pack(TexturePackOf(Name + "/"));
			if (!HasPackName(Packs, Pack))
			{
				Packs.push_back(Pack);
			}
		}
		std::ranges::sort(Packs, [](const std::string& A, const std::string& B)
		{
			return std::ranges::lexicographical_compare(A, B, [](char X, char Y) { return Lower(X) < Lower(Y); });
		});
		return Packs;
	}
}
