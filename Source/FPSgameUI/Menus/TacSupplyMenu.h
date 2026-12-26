#pragma once

#include "Player/TacTeamView.h"
#include "Widgets/TacControls.h"
#include "TacSupplyMenu.generated.h"

class UTacFirearmDefinition;
class UTacGauge;

/** One article on the dial, with what the server would say to buying it right now. */
struct FTacDialArticle
{
	TWeakObjectPtr<const UTacItemDefinition> Item;
	ETacPurchaseResult Result = ETacPurchaseResult::Success;
	bool bOwned = false;
};

/**
 * The supply dial: categories on an inner ring around the funds, the articles of the chosen category fanned out on
 * an outer ring in the same direction. Hovering a category opens it, so a purchase is one sweep and one click.
 * Right click returns an article during staging.
 */
UCLASS()
class FPSGAMEUI_API UTacSupplyDial : public UTacWidget
{
	GENERATED_BODY()

public:
	struct FCategory
	{
		FText Name;
		TArray<ETacItemCategory> Kinds;
	};

	TFunction<void(const UTacItemDefinition*)> OnBuy;
	TFunction<void(const UTacItemDefinition*)> OnReturn;
	TFunction<void(const UTacItemDefinition*)> OnHover;

	static const TArray<FCategory>& GetCategories();

	void SelectCategory(int32 Index);
	int32 GetCategory() const { return Category; }
	const TArray<FTacDialArticle>& GetArticles() const { return Articles; }
	/** Re-reads what may be bought. Cheap enough for a few times per second. */
	void RefreshArticles(const class ATacPlayerState* Self);
	void SetFunds(const FText& InFunds, const FText& InNote) { Funds = InFunds; FundsNote = InNote; }

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
	/** Start angle (screen degrees) and width of an article sector. */
	void GetArticleSpan(int32 Index, float& OutStart, float& OutSweep) const;
	float GetCategoryStart(int32 Index) const;
	void UpdateHover(const FGeometry& Geometry, const FVector2D& ScreenPosition);

	TArray<FTacDialArticle> Articles;
	FText Funds;
	FText FundsNote;
	int32 Category = 2;
	int32 HotCategory = INDEX_NONE;
	int32 HotArticle = INDEX_NONE;
	int32 PressedArticle = INDEX_NONE;
	/** 0..1, the articles fanning out after a category change. */
	float Fan = 1.f;
};

/**
 * Purchase screen: the dial in the middle, header, saved loadouts and crew on the left, facts about the hovered
 * article on the right. Everything can still be bought with two number keys (category, article).
 * Availability is computed with the same function the server uses, so the screen cannot promise what gets refused.
 */
UCLASS()
class FPSGAMEUI_API UTacSupplyMenu : public UTacWidget
{
	GENERATED_BODY()

public:
	void Open();
	void ShowResult(const UTacItemDefinition* Item, ETacPurchaseResult Result);

protected:
	virtual UWidget* Build() override;
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void ShowDetails(const UTacItemDefinition* Item);
	void AddStat(const FText& Label, float Fraction, const FText& Value);
	void AddFirearmStats(const UTacFirearmDefinition& Firearm);
	void Buy(const UTacItemDefinition* Item);
	void Refresh();
	void RefreshPresets();
	void RefreshCrew();

	UPROPERTY(Transient)
	TObjectPtr<UTacSupplyDial> Dial;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> PresetButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Clock;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Message;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailIcon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailStatus;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> DetailStats;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Crew;

	UPROPERTY(Transient)
	TArray<FTacTeammateInfo> ShownCrew;

	UPROPERTY(Transient)
	TObjectPtr<const UTacItemDefinition> Detailed;

	/** True after a category was picked by key: the next number means an article. */
	bool bArticleKeys = false;
	double NextRefresh = 0.0;
	double MessageUntil = 0.0;
};
