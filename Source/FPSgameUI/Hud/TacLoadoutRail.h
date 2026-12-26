#pragma once

#include "Hud/TacHudElement.h"
#include "TacLoadoutRail.generated.h"

class ATacWeapon;
class UTacGauge;

/**
 * Bottom right: everything carried, one row per slot in the order of the number keys. The row in hand opens up and
 * shows ammunition, so weapon and ammunition are read in one place.
 */
UCLASS()
class FPSGAMEUI_API UTacLoadoutRail : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	void Rebuild(const FTacHudContext& Context);
	UWidget* MakeItemRow(const ATacWeapon& Weapon, bool bActive);
	void RefreshAmmo(const ATacWeapon* Active);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Rows;

	//~ Parts of the open row. Null while nothing with ammunition is in hand.
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Magazine;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Reserve;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> AmmoBar;

	/** Identity of the inventory on display. */
	TTacShown<uint32> ShownInventory;
	TTacShown<int32> ShownMagazine;
	TTacShown<int32> ShownReserve;
};
