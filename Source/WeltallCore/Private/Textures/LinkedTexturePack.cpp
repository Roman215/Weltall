#include "Textures/LinkedTexturePack.h"

#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>

namespace Weltall
{
	namespace
	{
		constexpr std::uintmax_t MostLinkBytes = 64 * 1024;
	}

	std::optional<FLinkedTexturePack> ReadLinkedPack(const std::filesystem::path& File)
	{
		std::error_code Error;
		const std::uintmax_t Size = std::filesystem::file_size(File, Error);
		if (Error || Size > MostLinkBytes)
		{
			return std::nullopt;
		}
		std::ifstream In(File, std::ios::binary);
		FLinkedTexturePack Link;
		std::string Bytes;
		if (!std::getline(In, Link.Address) || !std::getline(In, Bytes) || Link.Address.empty())
		{
			return std::nullopt;
		}
		const char* End = Bytes.data() + Bytes.size();
		const auto Read = std::from_chars(Bytes.data(), End, Link.Bytes);
		return Read.ec == std::errc() && Read.ptr == End ? std::optional(std::move(Link)) : std::nullopt;
	}

	bool WriteLinkedPack(const std::filesystem::path& File, const FLinkedTexturePack& Link)
	{
		if (Link.Address.empty() || Link.Address.find('\n') != std::string::npos)
		{
			return false;
		}
		std::ofstream Out(File, std::ios::binary | std::ios::trunc);
		Out << Link.Address << '\n' << Link.Bytes << '\n';
		Out.close();
		return !Out.fail();
	}
}
