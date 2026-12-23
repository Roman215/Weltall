#pragma once

#include "CoreMinimal.h"
#include "Host/UpdateCheck.h"
#include "Host/WebPages.h"
#include "Subsystems/GameInstanceSubsystem.h"

#include "UpdatesSubsystem.generated.h"

/** Whether a newer version of the game is out: asked for as the game starts, unless the player's settings say not to, and from the menus. */
UCLASS()
class WELTALL_API UUpdatesSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** For the menus and the title. */
	Weltall::IMenuUpdates* Updates();

private:
	TUniquePtr<Weltall::IWebPages> Web;
	TUniquePtr<Weltall::FUpdateCheck> Check;
};
