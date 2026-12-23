#pragma once

#include "CoreMinimal.h"
#include "Foundation/Result.h"
#include "Game/GameRun.h"
#include "Screens/GameScreen.h"

#include <array>
#include <functional>

/** The game (Weltall::FGameRun) on screen, as the core shows it (Weltall::FGameDisplay). */
class WELTALL_API FGameLoopScreen final : public IGameScreen, private Weltall::IGameRunView
{
public:
	/** Starts the game's sound afresh, as the console's start-up does, and returns it; null when it cannot. It must outlive the next call. */
	using FStartSound = std::function<Weltall::FGameSoundSession*()>;

	/**
	 * The game powered on with a disc and the player's settings, the game's other disc beside it when
	 * the player has it (its movies play once the game asks for it); the discs must outlive the screen.
	 * The reason when it cannot start.
	 */
	static Weltall::TResult<TSharedRef<FGameLoopScreen>> PowerOn(const Weltall::FIso9660& Disc, FStartSound StartSound,
		const Weltall::FPlayerSettings& Settings, const Weltall::FIso9660* OtherDisc = nullptr);

	/** For the tools that stage a scene: a new game entering field map Number at once (bits 14 and 15: in gears), the game as Staged leaves it; the reason when it cannot start. */
	static Weltall::TResult<TSharedRef<FGameLoopScreen>> EnterField(const Weltall::FIso9660& Disc, FStartSound StartSound, uint16 Number,
		const Weltall::FPlayerSettings& Settings, Weltall::FGameRun::FStateStaged Staged = nullptr);

	explicit FGameLoopScreen(Weltall::FGameRunSetup Setup);
	virtual ~FGameLoopScreen() override;

	/** The game the screen shows, which takes what the host has for it. */
	Weltall::FGameRun& Run() { return Game; }
	const Weltall::FGameRun& Run() const { return Game; }

	virtual void Update(double DeltaSeconds, Weltall::FPadState Held) override { Game.Update(DeltaSeconds, Held); }
	virtual void AddViewInput(const Weltall::FFieldViewInput& Input) override { Game.AddViewInput(Input); }
	virtual bool UsesShouldersForSpeed() const override { return Game.UsesShouldersForSpeed(); }
	virtual void PressPortKey(Weltall::EControlAction Action) override { Game.PressPortKey(Action); }
	virtual bool HoldsGame() const override { return Game.HoldsGame(); }
	virtual void SetPads(const Weltall::FGamePads& Pads) override { Game.SetPads(Pads); }
	virtual bool ReadsSecondPad() const override { return Game.ReadsSecondPad(); }
	virtual std::array<bool, 2> Motors() const override { return Game.Motors(); }
	virtual TSharedRef<const IScreenFrame> CaptureFrame() const override;

	/** Whether the menus draw past the 320 x 224 screen's edges where a wider display shows them; off, as the original clips them. */
	void SetMenuDrawingAreaWide(bool bWide);

private:
	virtual void StartConsole() override;
	virtual void Follow(bool bNewProgram) override;

	struct FDisplay;

	Weltall::FGameRun Game;
	TUniquePtr<FDisplay> Display;
};
