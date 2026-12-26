#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "TacMenuMode.generated.h"

/** Controller of the main menu: shows the cursor and the menu HUD, has no body. */
UCLASS()
class FPSGAME_API ATacMenuController : public APlayerController
{
	GENERATED_BODY()

public:
	ATacMenuController();

protected:
	virtual void BeginPlay() override;
};

/** Front-end game mode of the menu map. */
UCLASS()
class FPSGAME_API ATacMenuMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATacMenuMode();

protected:
	/** The controller chooses its HUD itself, see ATacMenuController::BeginPlay. */
	virtual void InitializeHUDForPlayer_Implementation(APlayerController* NewPlayer) override {}
};
