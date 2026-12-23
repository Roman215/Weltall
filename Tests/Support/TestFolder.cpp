#include "Support/TestFolder.h"

#include "Foundation/WholeFiles.h"

#include <catch_amalgamated.hpp>

#include <system_error>

namespace Weltall::Testing
{
	FTestFolder::FTestFolder(const char* Name) : Path(std::filesystem::temp_directory_path() / Name)
	{
		std::error_code Error;
		std::filesystem::remove_all(Path, Error);
		std::filesystem::create_directories(Path, Error);
		REQUIRE_FALSE(Error);
	}

	FTestFolder::~FTestFolder()
	{
		std::error_code Error;
		std::filesystem::remove_all(Path, Error);
	}

	void FTestFolder::Put(const std::filesystem::path& Relative, std::string_view Text) const
	{
		REQUIRE_FALSE(ReplaceWholeFile(Path / Relative, std::span(reinterpret_cast<const uint8*>(Text.data()), Text.size())));
	}

	std::string FTestFolder::Read(const std::filesystem::path& Relative) const
	{
		const auto Bytes = ReadWholeFile(Path / Relative);
		REQUIRE(Bytes);
		return *Bytes ? std::string((*Bytes)->begin(), (*Bytes)->end()) : "(none)";
	}
}
