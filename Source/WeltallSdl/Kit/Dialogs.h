#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

struct SDL_Window;

namespace SdlKit
{
	/**
	 * Shows Text over Window with a button for each of Buttons and waits for the player; the button's number, the first
	 * being what Enter presses and the last what Escape does. -1 where the message is only logged: nobody is there, or the
	 * system has no message to show.
	 */
	int ShowMessage(SDL_Window* Window, const char* Title, const std::string& Text, const std::vector<std::string>& Buttons);

	/** The desktop's own folder dialog, one at a time, open while the game goes on. */
	class FFolderDialog
	{
	public:
		FFolderDialog();
		~FFolderDialog();

		/** Whether this system has one a program can open. */
		static bool IsAvailable();

		/** Opens it over Window, showing Folder (UTF-8); false while it is open. */
		bool Open(SDL_Window* Window, const std::string& Folder);
		bool IsOpen() const;

		/** The folder the player chose since the last call (UTF-8); none while the dialog is open or where they closed it. */
		std::optional<std::string> TakeChosen();

	private:
		/** What the dialog's thread tells; it may outlive the dialog. */
		struct FState;
		std::shared_ptr<FState> State;
	};
}
