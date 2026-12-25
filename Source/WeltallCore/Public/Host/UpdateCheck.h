#pragma once

#include "Menu/MenuUpdates.h"

#include <functional>
#include <string>
#include <string_view>

namespace Weltall
{
	class IWebPages;

	/** Asks GitHub for the port's newest release and compares it with the version running. */
	class FUpdateCheck final : public IMenuUpdates
	{
	public:
		/** The newest release as GitHub's service tells it, and the page the player downloads it from. */
		static constexpr std::string_view ReleaseAddress = "https://api.github.com/repos/Roman215/Weltall/releases/latest";
		static constexpr std::string_view PageAddress = "https://github.com/Roman215/Weltall/releases/latest";

		/** Takes a line for the log. */
		using FLogged = std::function<void(const std::string& Line)>;

		/** InVersion: the one running. InWeb must outlive the check. */
		WELTALLCORE_API FUpdateCheck(IWebPages& InWeb, std::string InVersion, FLogged InLogged);

		WELTALLCORE_API FUpdateNews News() override;
		WELTALLCORE_API bool Check() override;
		WELTALLCORE_API bool OpenPage() override;

	private:
		void Read(const std::string& Body);

		IWebPages& Web;
		std::string Version;
		FLogged Log;
		FUpdateNews Known;
		/** The question under way. */
		uint32 Asked = 0;
	};
}
