#include "Shell/FolderDialog.h"

#include "Async/Async.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericWindow.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Widgets/SWindow.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <shobjidl.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
#if PLATFORM_WINDOWS
	/** The game's window, which the dialog stays over and keeps the keyboard and mouse from while it is open. */
	HWND GameWindow()
	{
		const TSharedPtr<SWindow> Window = GEngine != nullptr && GEngine->GameViewport != nullptr ? GEngine->GameViewport->GetWindow() : nullptr;
		return Window && Window->GetNativeWindow() ? static_cast<HWND>(Window->GetNativeWindow()->GetOSWindowHandle()) : nullptr;
	}

	/** Windows' folder dialog, run on a thread of its own (COM's single-threaded apartment): the folder, or empty. */
	FString ChooseOnWindows(const FString& Title, const FString& Start, HWND Owner)
	{
		FString Chosen;
		if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE)))
		{
			return Chosen;
		}
		IFileOpenDialog* Dialog = nullptr;
		if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&Dialog))))
		{
			FILEOPENDIALOGOPTIONS Options = 0;
			Dialog->GetOptions(&Options);
			Dialog->SetOptions(Options | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
			Dialog->SetTitle(*Title);
			IShellItem* Shown = nullptr;
			if (!Start.IsEmpty() && SUCCEEDED(SHCreateItemFromParsingName(*FPaths::ConvertRelativePathToFull(Start).Replace(TEXT("/"), TEXT("\\")), nullptr, IID_PPV_ARGS(&Shown))))
			{
				Dialog->SetFolder(Shown);
				Shown->Release();
			}
			IShellItem* Result = nullptr;
			if (SUCCEEDED(Dialog->Show(Owner)) && SUCCEEDED(Dialog->GetResult(&Result)))
			{
				PWSTR Path = nullptr;
				if (SUCCEEDED(Result->GetDisplayName(SIGDN_FILESYSPATH, &Path)))
				{
					Chosen = Path;
					CoTaskMemFree(Path);
				}
				Result->Release();
			}
			Dialog->Release();
		}
		CoUninitialize();
		return Chosen;
	}
#endif

#if PLATFORM_LINUX
	/** The desktop's dialog program on the PATH, KDE's first on KDE and GNOME's first elsewhere; empty where none can show. */
	FString LinuxDialogProgram()
	{
		const FString Desktop = FPlatformMisc::GetEnvironmentVariable(TEXT("XDG_CURRENT_DESKTOP"));
		const bool bDisplay = !FPlatformMisc::GetEnvironmentVariable(TEXT("DISPLAY")).IsEmpty() || !FPlatformMisc::GetEnvironmentVariable(TEXT("WAYLAND_DISPLAY")).IsEmpty();
		// Steam's gaming mode shows one program at a time, the game: a dialog would open behind it.
		if (!bDisplay || Desktop.Contains(TEXT("gamescope")))
		{
			return {};
		}
		const bool bKde = Desktop.Contains(TEXT("KDE"));
		TArray<FString> Folders;
		FPlatformMisc::GetEnvironmentVariable(TEXT("PATH")).ParseIntoArray(Folders, TEXT(":"));
		for (const TCHAR* Program : bKde ? TArray<const TCHAR*>{TEXT("kdialog"), TEXT("zenity")} : TArray<const TCHAR*>{TEXT("zenity"), TEXT("kdialog")})
		{
			for (const FString& Folder : Folders)
			{
				const FString Path = FPaths::Combine(Folder, Program);
				if (FPaths::FileExists(Path))
				{
					return Path;
				}
			}
		}
		return {};
	}

	/** The dialog program run until it closes: the folder it prints, or empty. Arguments go in quotes, which they lose. */
	FString ChooseOnLinux(const FString& Program, const FString& Title, const FString& Start)
	{
		const auto Quoted = [](const FString& Argument) { return TEXT("\"") + Argument.Replace(TEXT("\""), TEXT("")) + TEXT("\""); };
		const FString Arguments = FPaths::GetCleanFilename(Program) == TEXT("kdialog")
			? FString::Join(TArray<FString>{TEXT("--title"), Quoted(Title), TEXT("--getexistingdirectory"), Quoted(Start)}, TEXT(" "))
			: FString::Join(TArray<FString>{TEXT("--file-selection"), TEXT("--directory"), Quoted(TEXT("--title=") + Title), Quoted(TEXT("--filename=") + Start + TEXT("/"))}, TEXT(" "));
		int32 Code = -1;
		FString Printed;
		FString Errors;
		if (!FPlatformProcess::ExecProcess(*Program, *Arguments, &Code, &Printed, &Errors) || Code != 0)
		{
			return {};
		}
		return Printed.TrimStartAndEnd();
	}
#endif
}

namespace FolderDialog
{
	bool IsAvailable()
	{
#if PLATFORM_WINDOWS
		return true;
#elif PLATFORM_LINUX
		return !LinuxDialogProgram().IsEmpty();
#else
		return false;
#endif
	}

	void Open(const FString& Title, const FString& Start, TFunction<void(const FString&)> Chosen)
	{
		auto Tell = [Chosen = MoveTemp(Chosen)](FString Folder) mutable
		{
			AsyncTask(ENamedThreads::GameThread, [Chosen = MoveTemp(Chosen), Folder = MoveTemp(Folder)]() { Chosen(Folder); });
		};
#if PLATFORM_WINDOWS
		Async(EAsyncExecution::Thread, [Title, Start, Owner = GameWindow(), Tell]() mutable { Tell(ChooseOnWindows(Title, Start, Owner)); });
#elif PLATFORM_LINUX
		const FString Program = LinuxDialogProgram();
		if (Program.IsEmpty())
		{
			Tell(FString());
			return;
		}
		Async(EAsyncExecution::Thread, [Program, Title, Start, Tell]() mutable { Tell(ChooseOnLinux(Program, Title, Start)); });
#else
		Tell(FString());
#endif
	}
}
