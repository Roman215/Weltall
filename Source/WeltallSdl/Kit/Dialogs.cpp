#include "Kit/Dialogs.h"

#include "Kit/Window.h"

#include <SDL3/SDL_dialog.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_messagebox.h>

#include <mutex>
#include <utility>

namespace SdlKit
{
	int ShowMessage(SDL_Window* Window, const char* Title, const std::string& Text, const std::vector<std::string>& Buttons)
	{
		if (IsUnattended())
		{
			SDL_Log("%s: %s", Title, Text.c_str());
			return -1;
		}
		std::vector<SDL_MessageBoxButtonData> Shown;
		for (std::size_t Index = 0; Index < Buttons.size(); ++Index)
		{
			const SDL_MessageBoxButtonFlags First = Index == 0 ? SDL_MESSAGEBOX_BUTTON_RETURNKEY_DEFAULT : 0;
			const SDL_MessageBoxButtonFlags Last = Index + 1 == Buttons.size() ? SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT : 0;
			Shown.push_back({First | Last, static_cast<int>(Index), Buttons[Index].c_str()});
		}
		SDL_MessageBoxData Message{};
		Message.flags = SDL_MESSAGEBOX_INFORMATION | SDL_MESSAGEBOX_BUTTONS_LEFT_TO_RIGHT;
		Message.window = Window;
		Message.title = Title;
		Message.message = Text.c_str();
		Message.numbuttons = static_cast<int>(Shown.size());
		Message.buttons = Shown.data();
		int Pressed = -1;
		if (!SDL_ShowMessageBox(&Message, &Pressed))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The system shows no message (%s): %s", SDL_GetError(), Text.c_str());
			return -1;
		}
		return Pressed >= 0 ? Pressed : static_cast<int>(Buttons.size()) - 1;
	}

	struct FFolderDialog::FState
	{
		std::mutex Access;
		bool bOpen = false;
		std::optional<std::string> Chosen;

		static void SDLCALL Told(void* Data, const char* const* Folders, int)
		{
			const std::unique_ptr<std::shared_ptr<FState>> State(static_cast<std::shared_ptr<FState>*>(Data));
			const std::lock_guard Lock((*State)->Access);
			(*State)->bOpen = false;
			if (Folders == nullptr)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The folder dialog cannot open: %s", SDL_GetError());
			}
			else if (Folders[0] != nullptr)
			{
				(*State)->Chosen = Folders[0];
			}
		}
	};

	FFolderDialog::FFolderDialog() : State(std::make_shared<FState>())
	{
	}

	FFolderDialog::~FFolderDialog() = default;

	bool FFolderDialog::IsAvailable()
	{
#if defined(SDL_PLATFORM_IOS) || defined(SDL_PLATFORM_ANDROID)
		return false;
#else
		return !IsUnattended();
#endif
	}

	bool FFolderDialog::Open(SDL_Window* Window, const std::string& Folder)
	{
		{
			const std::lock_guard Lock(State->Access);
			if (State->bOpen)
			{
				return false;
			}
			State->bOpen = true;
			State->Chosen.reset();
		}
		SDL_ShowOpenFolderDialog(&FState::Told, new std::shared_ptr<FState>(State), Window, Folder.empty() ? nullptr : Folder.c_str(), false);
		return true;
	}

	bool FFolderDialog::IsOpen() const
	{
		const std::lock_guard Lock(State->Access);
		return State->bOpen;
	}

	std::optional<std::string> FFolderDialog::TakeChosen()
	{
		const std::lock_guard Lock(State->Access);
		return std::exchange(State->Chosen, std::nullopt);
	}
}
