#pragma once

#include "CoreMinimal.h"

namespace Weltall { class FPlayerTyping; }

/** The text the menu asks for, typed into the dialog that Android shows over the game. */
class FScreenKeyboard
{
public:
	/** InTyping must outlive it. */
	explicit FScreenKeyboard(Weltall::FPlayerTyping& InTyping) : Typing(InTyping) {}
	~FScreenKeyboard();

	/** Each frame: a dialog is opened for each text asked for, and one closed without an answer ends the typing. */
	void Follow(float DeltaSeconds);

private:
	class FEntry;

	void Forget();

	Weltall::FPlayerTyping& Typing;
	/** The text the dialog is for, by its count; 0 for none. */
	uint32 Count = 0;
	TSharedPtr<FEntry> Entry;
	bool bWasShown = false;
	/** Since the dialog was last seen, or was asked for. */
	float SecondsGone = 0.0f;
};
