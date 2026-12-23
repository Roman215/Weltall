#include "Foundation/WrittenText.h"

#include "Foundation/PathText.h"

#if defined(_WIN32)
#include <clocale>
#include <cstdlib>
#endif

namespace Weltall
{
	namespace
	{
		/** What stands for a character that cannot be read. */
		constexpr uint32 Replacement = 0xFFFD;

		void Append(std::string& Text, uint32 Point)
		{
			const auto Add = [&Text](uint32 Byte) { Text.push_back(static_cast<char>(Byte)); };
			if (Point < 0x80)
			{
				Add(Point);
			}
			else if (Point < 0x800)
			{
				Add(0xC0 | Point >> 6);
				Add(0x80 | (Point & 0x3F));
			}
			else if (Point < 0x10000)
			{
				Add(0xE0 | Point >> 12);
				Add(0x80 | (Point >> 6 & 0x3F));
				Add(0x80 | (Point & 0x3F));
			}
			else
			{
				Add(0xF0 | Point >> 18);
				Add(0x80 | (Point >> 12 & 0x3F));
				Add(0x80 | (Point >> 6 & 0x3F));
				Add(0x80 | (Point & 0x3F));
			}
		}

		std::string FromUtf16(std::span<const uint8> Bytes, bool bLowFirst)
		{
			const auto UnitAt = [Bytes, bLowFirst](std::size_t At) -> uint32
			{
				return bLowFirst ? Bytes[At] | static_cast<uint32>(Bytes[At + 1]) << 8 : static_cast<uint32>(Bytes[At]) << 8 | Bytes[At + 1];
			};
			std::string Text;
			for (std::size_t At = 0; At + 1 < Bytes.size(); At += 2)
			{
				const uint32 Unit = UnitAt(At);
				if (Unit < 0xD800 || Unit > 0xDFFF)
				{
					Append(Text, Unit);
					continue;
				}
				const uint32 Next = Unit < 0xDC00 && At + 3 < Bytes.size() ? UnitAt(At + 2) : 0;
				if (Next < 0xDC00 || Next > 0xDFFF)
				{
					Append(Text, Replacement);
					continue;
				}
				Append(Text, 0x10000 + ((Unit - 0xD800) << 10) + (Next - 0xDC00));
				At += 2;
			}
			return Text;
		}

#if defined(_WIN32)
		bool IsUtf8(std::string_view Text)
		{
			for (std::size_t At = 0; At < Text.size();)
			{
				const uint8 Lead = static_cast<uint8>(Text[At++]);
				const std::size_t Following = Lead < 0x80 ? 0 : Lead >= 0xC2 && Lead < 0xE0 ? 1 : Lead >= 0xE0 && Lead < 0xF0 ? 2 : Lead >= 0xF0 && Lead < 0xF5 ? 3 : 4;
				if (Following == 4 || Text.size() - At < Following)
				{
					return false;
				}
				for (std::size_t Byte = 0; Byte < Following; ++Byte, ++At)
				{
					if ((static_cast<uint8>(Text[At]) & 0xC0) != 0x80)
					{
						return false;
					}
				}
			}
			return true;
		}

		/** Text in the system's ANSI code page; what is not that is read a byte a character, as std::filesystem would end the program over it. */
		std::wstring FromSystemText(const std::string& Text)
		{
			std::wstring Wide(Text.size() + 1, L'\0');
			std::size_t Length = 0;
			const _locale_t System = _create_locale(LC_CTYPE, ".ACP");
			const errno_t Failed = _mbstowcs_s_l(&Length, Wide.data(), Wide.size(), Text.c_str(), _TRUNCATE, System);
			_free_locale(System);
			if (Failed != 0 || Length == 0)
			{
				return std::wstring(reinterpret_cast<const uint8*>(Text.data()), reinterpret_cast<const uint8*>(Text.data()) + Text.size());
			}
			Wide.resize(Length - 1);
			return Wide;
		}
#endif
	}

	std::string WrittenText(std::span<const uint8> Bytes)
	{
		if (Bytes.size() >= 3 && Bytes[0] == 0xEF && Bytes[1] == 0xBB && Bytes[2] == 0xBF)
		{
			Bytes = Bytes.subspan(3);
		}
		else if (Bytes.size() >= 2 && Bytes[0] == 0xFF && Bytes[1] == 0xFE)
		{
			return FromUtf16(Bytes.subspan(2), true);
		}
		else if (Bytes.size() >= 2 && Bytes[0] == 0xFE && Bytes[1] == 0xFF)
		{
			return FromUtf16(Bytes.subspan(2), false);
		}
		return std::string(Bytes.begin(), Bytes.end());
	}

	std::filesystem::path NamedPath(std::string_view Name)
	{
#if defined(_WIN32)
		if (!IsUtf8(Name))
		{
			return std::filesystem::path(FromSystemText(std::string(Name)));
		}
		return TextPath(Name);
#else
		return std::filesystem::path(Name);
#endif
	}
}
