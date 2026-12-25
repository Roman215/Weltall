#include "Input/ScreenKeyboard.h"

#include "Framework/Application/SlateApplication.h"
#include "Host/PlayerTyping.h"
#include "Menu/OptionsText.h"
#include "Widgets/Input/IVirtualKeyboardEntry.h"

#if PLATFORM_ANDROID
#include "Android/AndroidApplication.h"
#include "Android/AndroidJNI.h"
#endif

#include <string>

namespace
{
	/** How long a dialog that is gone may take to give its answer, and one that was asked for to appear. */
	constexpr float ClosedSeconds = 0.5f;
	constexpr float OpeningSeconds = 5.0f;

	/** The engine tells nobody of a dialog that is cancelled, so the game's activity is asked (Weltall_UPL.xml). */
	bool IsDialogShown()
	{
#if PLATFORM_ANDROID
		JNIEnv* Env = FAndroidApplication::GetJavaEnv();
		static const jmethodID Method = FJavaWrapper::FindMethod(Env, FJavaWrapper::GameActivityClassID, "AndroidThunkJava_WeltallIsTyping", "()Z", false);
		return FJavaWrapper::CallBooleanMethod(Env, FJavaWrapper::GameActivityThis, Method);
#else
		return false;
#endif
	}
}

/** A text asked for, as the dialog takes it. */
class FScreenKeyboard::FEntry final : public IVirtualKeyboardEntry
{
public:
	explicit FEntry(Weltall::FPlayerTyping& InTyping) : Typing(InTyping), Count(InTyping.Asked()) {}

	virtual void SetTextFromVirtualKeyboard(const FText& NewText, ETextEntryType Kind) override
	{
		if (Typing.IsAsked() && Typing.Asked() == Count)
		{
			Typing.Replace(std::string(TCHAR_TO_UTF8(*NewText.ToString())));
			if (Kind == ETextEntryType::TextEntryAccepted)
			{
				Typing.Close(Weltall::ETypingEnd::Done);
			}
		}
	}

	virtual FText GetText() const override { return FText::FromString(FString(UTF8_TO_TCHAR(Typing.Text().c_str()))); }

	virtual FText GetHintText() const override
	{
		namespace Text = Weltall::OptionsText::Achievements;
		return FText::FromString(FString(UTF8_TO_TCHAR(std::string(Typing.IsSecret() ? Text::Password.Label : Text::Name.Label).c_str())));
	}

	virtual EKeyboardType GetVirtualKeyboardType() const override { return Typing.IsSecret() ? Keyboard_Password : Keyboard_Default; }
	virtual FVirtualKeyboardOptions GetVirtualKeyboardOptions() const override { return {}; }
	virtual bool IsMultilineEntry() const override { return false; }
	virtual void SetSelectionFromVirtualKeyboard(int, int) override {}
	virtual bool GetSelection(int&, int&) override { return false; }

private:
	Weltall::FPlayerTyping& Typing;
	uint32 Count;
};

FScreenKeyboard::~FScreenKeyboard()
{
	Forget();
}

void FScreenKeyboard::Forget()
{
	if (Entry.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().ShowVirtualKeyboard(false, 0);
	}
	Entry.Reset();
}

void FScreenKeyboard::Follow(float DeltaSeconds)
{
	if (const uint32 Asked = Typing.IsAsked() ? Typing.Asked() : 0; Asked != Count)
	{
		Forget();
		Count = Asked;
		bWasShown = false;
		SecondsGone = 0.0f;
	}
	if (Count == 0 || !FSlateApplication::IsInitialized())
	{
		return;
	}
	const bool bShown = IsDialogShown();
	if (!Entry.IsValid())
	{
		// The dialog of the text before is closed first: there is one, and it opens for no other while it is there.
		if (!bShown)
		{
			Entry = MakeShared<FEntry>(Typing);
			FSlateApplication::Get().ShowVirtualKeyboard(true, 0, Entry);
		}
		return;
	}
	bWasShown |= bShown;
	SecondsGone = bShown ? 0.0f : SecondsGone + DeltaSeconds;
	if (SecondsGone > (bWasShown ? ClosedSeconds : OpeningSeconds))
	{
		Typing.Close(Weltall::ETypingEnd::Cancelled);
	}
}
