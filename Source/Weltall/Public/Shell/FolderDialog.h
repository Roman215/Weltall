#pragma once

#include "CoreMinimal.h"

/**
 * The computer's own dialog for choosing a folder: Windows', or on a Linux desktop KDE's (kdialog) or GNOME's (zenity),
 * whichever is installed. None on Android, whose picker copies files in, nor in Steam's gaming mode.
 */
namespace FolderDialog
{
	/** Whether one can open here. */
	WELTALL_API bool IsAvailable();

	/**
	 * Opens it over the game's window, Title on it and Start the folder it shows first; the game goes on meanwhile. Chosen
	 * is run on the game thread as it closes, with the folder chosen, or empty when the player cancelled or it could not
	 * open.
	 */
	WELTALL_API void Open(const FString& Title, const FString& Start, TFunction<void(const FString&)> Chosen);
}
