#include "Shell/UpdatesSubsystem.h"

#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/App.h"
#include "Shell/GameVersion.h"
#include "Shell/PlayerSettingsSubsystem.h"
#include "WeltallLog.h"

namespace
{
	constexpr float AnswerSeconds = 15.0f;

	/** The web through the engine's HTTP requests, which are answered on the game's thread. */
	class FHttpPages final : public Weltall::IWebPages
	{
	public:
		~FHttpPages() override
		{
			if (Request.IsValid())
			{
				Request->OnProcessRequestComplete().Unbind();
				Request->CancelRequest();
			}
		}

		bool Ask(const std::string& Address) override
		{
			if (Request.IsValid())
			{
				return false;
			}
			Request = FHttpModule::Get().CreateRequest();
			Request->SetVerb(TEXT("GET"));
			Request->SetURL(UTF8_TO_TCHAR(Address.c_str()));
			// The engine's own agent names the computer's system.
			Request->SetHeader(TEXT("User-Agent"), TEXT("Weltall/") + ProjectVersion());
			Request->SetTimeout(AnswerSeconds);
			Request->OnProcessRequestComplete().BindLambda([this](FHttpRequestPtr, FHttpResponsePtr Response, bool bAnswered)
			{
				Answer.emplace();
				if (bAnswered && Response.IsValid())
				{
					const TArray<uint8>& Content = Response->GetContent();
					Answer->Status = Response->GetResponseCode();
					Answer->Body.assign(reinterpret_cast<const char*>(Content.GetData()), static_cast<std::size_t>(Content.Num()));
				}
			});
			if (!Request->ProcessRequest())
			{
				Request.Reset();
				Answer.reset();
				return false;
			}
			return true;
		}

		std::optional<Weltall::FWebAnswer> TakeAnswer() override
		{
			std::optional<Weltall::FWebAnswer> Taken;
			if (Answer)
			{
				Taken.swap(Answer);
				Request.Reset();
			}
			return Taken;
		}

		bool Open(const std::string& Address) override
		{
			FString Error;
			FPlatformProcess::LaunchURL(UTF8_TO_TCHAR(Address.c_str()), nullptr, &Error);
			if (!Error.IsEmpty())
			{
				UE_LOG(LogWeltall, Warning, TEXT("No browser opened %hs: %s"), Address.c_str(), *Error);
			}
			return Error.IsEmpty();
		}

	private:
		FHttpRequestPtr Request;
		std::optional<Weltall::FWebAnswer> Answer;
	};
}

void UUpdatesSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const UPlayerSettingsSubsystem* Settings = Collection.InitializeDependency<UPlayerSettingsSubsystem>();
	Web = MakeUnique<FHttpPages>();
	Check = MakeUnique<Weltall::FUpdateCheck>(*Web, std::string(TCHAR_TO_UTF8(*ProjectVersion())),
		[](const std::string& Line) { UE_LOG(LogWeltall, Log, TEXT("%hs"), Line.c_str()); });
	if (Settings->Settings().bCheckForUpdates && !FApp::IsUnattended())
	{
		Check->Check();
	}
}

void UUpdatesSubsystem::Deinitialize()
{
	Check.Reset();
	Web.Reset();
	Super::Deinitialize();
}

Weltall::IMenuUpdates* UUpdatesSubsystem::Updates()
{
	return Check.Get();
}
