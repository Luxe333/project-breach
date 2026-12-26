#include "Menus/TacMenuHUD.h"

#include "Blueprint/UserWidget.h"
#include "GameFramework/PlayerController.h"
#include "Menus/TacFrontEnd.h"

void ATacMenuHUD::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* Controller = GetOwningPlayerController(); Controller && Controller->IsLocalController())
	{
		FrontEnd = CreateWidget<UTacFrontEnd>(Controller);
		FrontEnd->AddToPlayerScreen(0);
	}
}

void ATacMenuHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (FrontEnd)
	{
		FrontEnd->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

void ATacMenuHUD::TacPage(int32 Index)
{
	if (FrontEnd)
	{
		FrontEnd->ShowPage(Index);
	}
}
