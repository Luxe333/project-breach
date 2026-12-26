#pragma once

#include "Hud/TacHudElement.h"
#include "TacVitalsPanel.generated.h"

class UTacGauge;

/** Bottom left: health, armour and worn equipment of the viewed player, plus funds while buying is possible. */
UCLASS()
class FPSGAMEUI_API UTacVitalsPanel : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Health;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Armor;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> HealthBar;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> ArmorBar;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Vest;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Helmet;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Kit;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> FundsRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Funds;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SupplyHint;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Main;

	TTacShown<int32> ShownHealth;
	TTacShown<int32> ShownArmor;
	TTacShown<int32> ShownGear;
	TTacShown<int32> ShownFunds;
	TTacShown<int32> ShownHint;
};
