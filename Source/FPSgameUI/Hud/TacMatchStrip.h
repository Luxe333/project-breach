#pragma once

#include "Hud/TacHudElement.h"
#include "TacMatchStrip.generated.h"

class UTacGauge;

/** Top centre: clock, score and who is still standing. The bar below the clock runs dry from both ends. */
UCLASS()
class FPSGAMEUI_API UTacMatchStrip : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	/** One half of the strip. The widgets are kept alive by the widget tree. */
	struct FSide
	{
		UBorder* Plate = nullptr;
		UTextBlock* Score = nullptr;
		UImage* Emblem = nullptr;
		UHorizontalBox* Pips = nullptr;
		TTacShown<int32> ShownScore;
		TTacShown<int32> ShownPips;
	};

	UWidget* BuildSide(FSide& Side, bool bLeft);
	void RefreshSide(FSide& Side, const ATacGameState& Match, ETacTeam Team);
	void RefreshClock(const ATacGameState& Match, ETacTeam OwnTeam);

	FSide Own;
	FSide Other;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Caption;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> Tide;

	TTacShown<int32> ShownTenths;
	TTacShown<FString> ShownCaption;
};
