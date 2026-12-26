#pragma once

#include "Hud/TacHudElement.h"
#include "TacCentrePanel.generated.h"

class UTacGauge;

/** Around the centre of the screen: announcements above it, what can be used and how far it has got below it. */
UCLASS()
class FPSGAMEUI_API UTacCentrePanel : public UTacHudElement
{
	GENERATED_BODY()

public:
	/** Large line with an optional explanation, replaced by the next one. */
	void Announce(const FText& Title, const FText& Detail, const FLinearColor& Color, float Seconds = 3.2f);

	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	void RefreshBanner();
	void RefreshInteraction(const FTacHudContext& Context);
	void RefreshDirective(const FTacHudContext& Context);

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Banner;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BannerTitle;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BannerDetail;

	UPROPERTY(Transient)
	TObjectPtr<UImage> BannerRule;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> PromptRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptKey;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptText;

	UPROPERTY(Transient)
	TObjectPtr<UTacGauge> Progress;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> DirectiveRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Directive;

	double BannerStart = -100.0;
	double BannerEnd = -100.0;
	double NextSearch = 0.0;
	bool bHasPrompt = false;

	TTacShown<FString> ShownPrompt;
	TTacShown<FString> ShownDirective;
};
