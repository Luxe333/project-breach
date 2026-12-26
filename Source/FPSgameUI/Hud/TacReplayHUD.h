#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Widgets/TacWidget.h"
#include "TacReplayHUD.generated.h"

class UTacGauge;

/** Who is being watched, where in the recording, and which keys do what. */
UCLASS()
class FPSGAMEUI_API UTacReplayOverlay : public UTacWidget
{
	GENERATED_BODY()

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> Progress;
};

UCLASS()
class FPSGAMEUI_API ATacReplayHUD : public AHUD
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTacReplayOverlay> Overlay;
};
