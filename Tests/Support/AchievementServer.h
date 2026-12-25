#pragma once

#include "Host/WebPages.h"

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace Weltall::Testing
{
	/**
	 * RetroAchievements as a test plays it, with an account ("Fei", "Slam", whose token is "Relics") and a set of three
	 * achievements for the USA release's discs: one unlocked before, one for the tenth vertical blank after a console
	 * started, and one that is counted. Every answer comes with the next time it is asked for.
	 */
	class FAchievementServer final : public IWebPages
	{
	public:
		uint32 Ask(const FWebQuery& Query) override;
		std::optional<FWebAnswer> TakeAnswer(uint32 Number) override;
		bool Open(const std::string&) override { return false; }

		/** Whether a request of kind Kind ("login2") with Field ("p=Slam") in its form was asked. */
		bool WasAsked(std::string_view Kind, std::string_view Field = {}) const;

		/** False: nothing is answered. */
		bool bReached = true;
		/** False: the service has no disc of the game. */
		bool bKnowsDiscs = true;
		std::vector<FWebQuery> Asked;
		/** The pictures asked for. */
		int32 PicturesAsked = 0;

	private:
		FWebAnswer AnswerTo(const FWebQuery& Query);

		std::map<uint32, FWebAnswer> Answers;
		uint32 LastNumber = 0;
	};
}
