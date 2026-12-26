#pragma once

#include "Hud/TacHudElement.h"
#include "Player/TacTeamView.h"
#include "TacCrewList.generated.h"

/** Left edge: the player's own team with health, weapon, objective gear and, while buying, funds. */
UCLASS()
class FPSGAMEUI_API UTacCrewList : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	UWidget* MakeMemberRow(const FTacTeammateInfo& Info, bool bShowFunds, const FLinearColor& SideColor);

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Rows;

	UPROPERTY(Transient)
	TArray<FTacTeammateInfo> Shown;

	bool bShownFunds = false;
	ETacSide ShownSide = ETacSide::None;
};
