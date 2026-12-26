#include "Player/TacMenuMode.h"

#include "Camera/CameraActor.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "Settings/TacProjectSettings.h"
#include "Settings/TacUserSettings.h"

ATacMenuController::ATacMenuController()
{
	bShowMouseCursor = true;
	bAutoManageActiveCameraTarget = false;
}

void ATacMenuController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	if (UClass* HUDClass = UTacProjectSettings::Get().MenuHUDClass.TryLoadClass<AHUD>())
	{
		ClientSetHUD(HUDClass);
	}
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);
	UTacUserSettings::Get().DetectGraphicsOnce();
	UTacUserSettings::Get().ApplyRuntimeSettings(GetWorld());

	// The menu map supplies a camera that looks at something worth looking at.
	if (TActorIterator<ACameraActor> Camera(GetWorld()); Camera)
	{
		SetViewTarget(*Camera);
	}
}

ATacMenuMode::ATacMenuMode()
{
	PlayerControllerClass = ATacMenuController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
}
