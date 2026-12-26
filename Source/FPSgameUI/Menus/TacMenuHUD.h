#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "TacMenuHUD.generated.h"

class UTacFrontEnd;

/** Puts the main menu on the screen of the menu map. */
UCLASS()
class FPSGAMEUI_API ATacMenuHUD : public AHUD
{
	GENERATED_BODY()

public:
	/** Console: opens a page of the main menu by number, -1 closes it. */
	UFUNCTION(Exec)
	void TacPage(int32 Index);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTacFrontEnd> FrontEnd;
};
