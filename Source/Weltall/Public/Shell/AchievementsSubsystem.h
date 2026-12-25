#pragma once

#include "Achievements/Achievements.h"
#include "CoreMinimal.h"
#include "Host/PlayerTyping.h"
#include "Host/WebPages.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"

#include "AchievementsSubsystem.generated.h"

class FScreenKeyboard;

/** The game's achievements at RetroAchievements for the account the player signs in to, and the text they type to sign in. */
UCLASS()
class WELTALL_API UAchievementsSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Null in a run nobody attends: it would play for the player's account. */
	Weltall::FAchievements* Achievements() { return Followed.Get(); }
	Weltall::IMenuTyping* Typing() { return &Typed; }

	/** Whether the menu asks for text: the window then sends its letters and what is pasted here. */
	bool IsTyping() const { return Typed.IsAsked(); }
	void TypeLetter(TCHAR Letter);
	void Paste();

	virtual void Tick(float DeltaTime) override;
	virtual ETickableTickType GetTickableTickType() const override;
	virtual bool IsTickable() const override { return Keyboard.IsValid(); }
	virtual UWorld* GetTickableGameObjectWorld() const override;
	virtual TStatId GetStatId() const override;

private:
	TUniquePtr<Weltall::IWebPages> Web;
	TUniquePtr<Weltall::FAchievements> Followed;
	Weltall::FPlayerTyping Typed;
	/** Where the keyboard is on the screen. */
	TSharedPtr<FScreenKeyboard> Keyboard;
};
