#pragma once

#include "Host/WebPages.h"
#include "Kit/WebRequest.h"

#include <map>
#include <memory>

namespace Weltall::Sdl
{
	/** The web through the system's own requests, and its browser. */
	class FSystemWebPages final : public IWebPages
	{
	public:
		uint32 Ask(const FWebQuery& Query) override;
		std::optional<FWebAnswer> TakeAnswer(uint32 Number) override;
		bool Open(const std::string& Address) override;

	private:
		/** The questions not yet answered, by their numbers. */
		std::map<uint32, std::unique_ptr<SdlKit::FWebRequest>> Requests;
		uint32 LastNumber = 0;
	};
}
