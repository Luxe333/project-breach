#pragma once

#include "Widgets/TacWidget.h"
#include "TacScoreboard.generated.h"

/** Both teams with all statistics and the course of the match. Shown while the key is held and on the result screen. */
UCLASS()
class FPSGAMEUI_API UTacScoreboard : public UTacWidget
{
	GENERATED_BODY()

public:
	/** Inside another screen the board drops its own backdrop and header. */
	void SetEmbedded();

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Refresh();
	uint32 HashState() const;
	void FillTeam(UVerticalBox* Column, ETacTeam Team);
	void FillTimeline(ETacTeam Top);
	UWidget* MakeHeaderRow(ETacTeam Team);
	UWidget* MakePlayerRow(const ATacPlayerState& Player, bool bShowFunds);
	UWidget* MakeCell(const FText& Text, float Width, const FLinearColor& Color, bool bStrong = false);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Plate;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Header;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MapName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RulesName;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TeamOne;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> TeamTwo;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Timeline;

	double NextRefresh = 0.0;
	TTacShown<uint32> ShownState;
};
