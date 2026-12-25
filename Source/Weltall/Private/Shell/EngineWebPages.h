#pragma once

#include "CoreMinimal.h"
#include "Host/WebPages.h"
#include "Interfaces/IHttpRequest.h"

#include <optional>
#include <string>

/** The web through the engine's HTTP requests, which are answered on the game's thread, and the system's browser. */
class FEngineWebPages final : public Weltall::IWebPages
{
public:
	~FEngineWebPages() override;

	uint32 Ask(const Weltall::FWebQuery& Query) override;
	std::optional<Weltall::FWebAnswer> TakeAnswer(uint32 Number) override;
	bool Open(const std::string& Address) override;

private:
	struct FAsked
	{
		FHttpRequestRef Request;
		std::optional<Weltall::FWebAnswer> Answer;
	};

	/** The questions whose answers were not taken yet, by their numbers. */
	TMap<uint32, FAsked> Questions;
	uint32 LastNumber = 0;
};
