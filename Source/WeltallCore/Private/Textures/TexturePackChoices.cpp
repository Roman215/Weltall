#include "Textures/TexturePackChoices.h"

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
}
