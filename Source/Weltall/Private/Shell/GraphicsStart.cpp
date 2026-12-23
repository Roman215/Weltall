#include "Shell/GraphicsStart.h"

#if PLATFORM_WINDOWS

#include "CoreGlobals.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Host/SettingsKeeper.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "RHI.h"
#include "Shell/PlayerFolders.h"
#include "WeltallLog.h"

namespace
{
	/** The processor is held to a few frames ahead of the graphics card, so this many drawn means the card is at work. */
	constexpr int32 FirstFrames = 120;

	bool bLeftDirectX12 = false;
	/** This start's own note is there. */
	bool bNoted = false;
	int32 Frames = 0;

	/** The editor and the tools choose for themselves. */
	bool IsGame()
	{
		return !GIsEditor && !IsRunningCommandlet() && FApp::CanEverRender();
	}

	FString NoteFile()
	{
		return EnginePath(PlayerProfile().Settings / ".directx12-starting");
	}

	void WriteNote()
	{
		IFileManager::Get().MakeDirectory(*EnginePath(PlayerProfile().Settings), true);
		const TUniquePtr<IFileHandle> Note(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*NoteFile()));
		if (Note == nullptr)
		{
			return;
		}
		// To the disk itself: the computer may not come out of a hang but by its power button.
		Note->Flush(true);
		bNoted = true;
	}

	void DeleteNote()
	{
		IFileManager::Get().Delete(*NoteFile(), false, false, true);
		bNoted = false;
	}
}

void GraphicsStart::Choose()
{
	if (!IsGame())
	{
		return;
	}
	const Weltall::EGraphicsApi Chosen = Weltall::ReadSettingsFile(PlayerProfile().SettingsFile()).value_or(Weltall::FPlayerSettings{}).Display.Graphics;
	bLeftDirectX12 = IFileManager::Get().FileExists(*NoteFile());
	if (bLeftDirectX12)
	{
		UE_LOG(LogWeltall, Warning, TEXT("The last start with DirectX 12 never got through its first frames: DirectX 11 from now on (Options, Display, Graphics API)"));
	}
	const bool bDirectX11 = bLeftDirectX12 || Chosen == Weltall::EGraphicsApi::DirectX11;
	GConfig->SetString(TEXT("D3DRHIPreference"), TEXT("PreferredRHI"), bDirectX11 ? TEXT("dx11") : TEXT("dx12"), GGameUserSettingsIni);
}

bool GraphicsStart::HasLeftDirectX12()
{
	return bLeftDirectX12;
}

void GraphicsStart::KeptWithSettings()
{
	if (bLeftDirectX12)
	{
		DeleteNote();
	}
}

void GraphicsStart::CountFrame()
{
	if (Frames >= FirstFrames || !IsGame())
	{
		return;
	}
	if (Frames == 0 && RHIGetInterfaceType() == ERHIInterfaceType::D3D12)
	{
		WriteNote();
	}
	if (++Frames == FirstFrames && bNoted)
	{
		DeleteNote();
	}
}

void GraphicsStart::End()
{
	if (bNoted)
	{
		DeleteNote();
	}
}

#else

void GraphicsStart::Choose()
{
}

bool GraphicsStart::HasLeftDirectX12()
{
	return false;
}

void GraphicsStart::KeptWithSettings()
{
}

void GraphicsStart::CountFrame()
{
}

void GraphicsStart::End()
{
}

#endif
