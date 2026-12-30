#include "Host/UpdateCheck.h"

#include "Host/WebPages.h"

#include <array>
#include <charconv>
#include <optional>
#include <utility>

namespace Weltall
{
	namespace
	{
		constexpr std::string_view TestMark = "-test";

		/** A version's numbers, "1.0.6" or a release's tag "v1.0.6", the parts it leaves out 0. */
		using FVersionParts = std::array<uint16, 4>;

		std::optional<FVersionParts> ReadVersion(std::string_view Text)
		{
			if (Text.starts_with('v'))
			{
				Text.remove_prefix(1);
			}
			FVersionParts Parts{};
			for (std::size_t Part = 0; Part < Parts.size(); ++Part)
			{
				const auto [End, Error] = std::from_chars(Text.data(), Text.data() + Text.size(), Parts[Part]);
				if (Error != std::errc{})
				{
					return std::nullopt;
				}
				Text.remove_prefix(static_cast<std::size_t>(End - Text.data()));
				if (Text.empty())
				{
					return Parts;
				}
				if (Text.front() != '.')
				{
					return std::nullopt;
				}
				Text.remove_prefix(1);
			}
			return std::nullopt;
		}

		/** Whether Version is a build for testers, "1.1.3-test1", made before the release it names. */
		bool IsTestBuild(std::string_view Version)
		{
			return Version.find(TestMark) != std::string_view::npos;
		}

		/** The numbers as the port writes a version: three, and the fourth where there is one. */
		std::string VersionText(const FVersionParts& Parts)
		{
			std::string Text = std::to_string(Parts[0]) + "." + std::to_string(Parts[1]) + "." + std::to_string(Parts[2]);
			return Parts[3] == 0 ? Text : Text + "." + std::to_string(Parts[3]);
		}

		/** The release's tag. Inside the answer's texts a quote has a backslash before it, so the quoted key stands only where it is one. */
		std::string_view TagIn(std::string_view Body)
		{
			constexpr std::string_view Key = "\"tag_name\"";
			constexpr std::string_view Blank = " \t\r\n";
			std::size_t At = Body.find(Key);
			if (At == std::string_view::npos)
			{
				return {};
			}
			At = Body.find_first_not_of(Blank, At + Key.size());
			if (At == std::string_view::npos || Body[At] != ':')
			{
				return {};
			}
			At = Body.find_first_not_of(Blank, At + 1);
			if (At == std::string_view::npos || Body[At] != '"')
			{
				return {};
			}
			const std::size_t End = Body.find('"', At + 1);
			return End == std::string_view::npos ? std::string_view{} : Body.substr(At + 1, End - At - 1);
		}
	}

	FUpdateCheck::FUpdateCheck(IWebPages& InWeb, std::string InVersion, FLogged InLogged)
		: Web(InWeb), Version(std::move(InVersion)), Log(std::move(InLogged))
	{
	}

	FUpdateNews FUpdateCheck::News()
	{
		if (Known.State == EUpdateState::Asking)
		{
			if (const std::optional<FWebAnswer> Answer = Web.TakeAnswer(Asked))
			{
				Known = {EUpdateState::Failed};
				if (Answer->Status == 200)
				{
					Read(Answer->Body);
				}
				if (Known.State == EUpdateState::Failed)
				{
					Log("Could not learn of the newest release from GitHub (status " + std::to_string(Answer->Status) + ")");
				}
			}
		}
		return Known;
	}

	void FUpdateCheck::Read(const std::string& Body)
	{
		const std::optional<FVersionParts> Newest = ReadVersion(TagIn(Body));
		const std::optional<FVersionParts> Running = ReadVersion(std::string_view(Version).substr(0, Version.find(TestMark)));
		if (!Newest || !Running)
		{
			return;
		}
		if (*Newest > *Running || (*Newest == *Running && IsTestBuild(Version)))
		{
			Known = {EUpdateState::Newer, VersionText(*Newest)};
			Log("Weltall " + Known.Version + " is out; this is " + Version);
			return;
		}
		Known = {EUpdateState::Current};
		Log("Weltall " + Version + " is up to date (the newest release is " + VersionText(*Newest) + ")");
	}

	bool FUpdateCheck::Check()
	{
		if (Known.State == EUpdateState::Asking)
		{
			return false;
		}
		Asked = Web.Ask({std::string(ReleaseAddress)});
		Known = {Asked != 0 ? EUpdateState::Asking : EUpdateState::Failed};
		return Asked != 0;
	}

	bool FUpdateCheck::OpenPage()
	{
		return Web.Open(std::string(PageAddress));
	}
}
