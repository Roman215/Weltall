#pragma once

#include "Foundation/Types.h"

#include <string>

namespace Weltall
{
	/** What is known of the port's newest release. */
	enum class EUpdateState : uint8
	{
		/** Nothing was asked yet. */
		Unasked,
		/** Asked, the answer still to come. */
		Asking,
		/** The version running is the newest. */
		Current,
		/** A newer one is out. */
		Newer,
		/** No answer came, or none that names a version. */
		Failed,
	};

	struct FUpdateNews
	{
		EUpdateState State = EUpdateState::Unasked;
		/** The newer version's number, "1.0.6"; empty while none is known. */
		std::string Version{};

		bool operator==(const FUpdateNews&) const = default;
	};

	/** Whether a newer version of the port is out, for the options screen's row and the title. Nothing is downloaded or installed. */
	class IMenuUpdates
	{
	public:
		virtual ~IMenuUpdates() = default;
		/** What is known now; an answer that came since it was last asked is taken in. */
		virtual FUpdateNews News() = 0;
		/** Asks for the newest release; false when it cannot, or while an answer is still to come. */
		virtual bool Check() = 0;
		/** Opens the releases' page in the player's browser; false when it cannot. */
		virtual bool OpenPage() = 0;
	};
}
