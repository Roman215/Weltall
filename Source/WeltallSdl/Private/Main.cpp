#define SDL_MAIN_USE_CALLBACKS 1
#include <SDL3/SDL_main.h>

#include "App/SdlApp.h"

using Weltall::Sdl::FSdlApp;

SDL_AppResult SDL_AppInit(void** State, int ArgumentCount, char* Arguments[])
{
	std::unique_ptr<FSdlApp> App = FSdlApp::Start(ArgumentCount, Arguments);
	if (!App)
	{
		return SDL_APP_FAILURE;
	}
	*State = App.release();
	return SDL_APP_CONTINUE;
}

SDL_AppResult SDL_AppIterate(void* State)
{
	return static_cast<FSdlApp*>(State)->Iterate();
}

SDL_AppResult SDL_AppEvent(void* State, SDL_Event* Event)
{
	return static_cast<FSdlApp*>(State)->HandleEvent(*Event);
}

void SDL_AppQuit(void* State, SDL_AppResult)
{
	delete static_cast<FSdlApp*>(State);
	SDL_Quit();
}
