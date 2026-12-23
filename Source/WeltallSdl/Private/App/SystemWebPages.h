#pragma once

#include "Host/WebPages.h"
#include "Kit/WebRequest.h"

#include <memory>

namespace Weltall::Sdl
{
	/** The web through the system's own requests, and its browser. */
	class FSystemWebPages final : public IWebPages
	{
	public:
		bool Ask(const std::string& Address) override;
		std::optional<FWebAnswer> TakeAnswer() override;
		bool Open(const std::string& Address) override;

	private:
		std::unique_ptr<SdlKit::FWebRequest> Request;
	};
}
