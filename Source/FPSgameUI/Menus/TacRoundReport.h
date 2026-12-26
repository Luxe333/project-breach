#pragma once

#include "Widgets/TacWidget.h"
#include "TacRoundReport.generated.h"

class UTacButton;
class UTacScoreboard;
struct FTacRoundResult;

/** What happened and what it was worth: a compact panel after every round, the full result after the match. */
UCLASS()
class FPSGAMEUI_API UTacRoundReport : public UTacWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClosed;

	void ShowRound(const FTacRoundResult& Result);
	void ShowMatch();
	void Hide();
	/** Coins earned for the locker in the round just ended. May arrive before or after the round itself. */
	void ShowCoins(int32 Amount, int32 Kills);

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void FillIncome();
	void AddIncome(const FText& Label, int32 Amount, bool bTotal = false);

	//~ After a round
	UPROPERTY(Transient)
	TObjectPtr<UWidget> RoundPanel;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Emblem;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Title;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Reason;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Standout;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> OwnRound;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Income;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> CoinLine;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CoinText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MatchCoins;

	//~ After the match
	UPROPERTY(Transient)
	TObjectPtr<UWidget> MatchPanel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Verdict;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FinalScore;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NextMatch;

	UPROPERTY(Transient)
	TObjectPtr<UTacScoreboard> Board;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> Rematch;

	/** Income and statistics replicate a moment after the result, so the panel keeps filling for a short while. */
	double FillUntil = 0.0;
	double NextFill = 0.0;
	TTacShown<int32> ShownSeconds;
};
