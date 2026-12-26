#pragma once

#include "Cosmetics/TacLocker.h"
#include "Menus/TacFrontEnd.h"
#include "Widgets/TacControls.h"
#include "TacInventory.generated.h"

class UScrollBox;
class UTacShape;
class UTacCaseDefinition;
class UTacSkinDefinition;
class UTacWeaponDefinition;

/** One finish in the inventory grid. Copies of the same finish share a tile. */
UCLASS()
class FPSGAMEUI_API UTacSkinTile : public UTacPressable
{
	GENERATED_BODY()

public:
	void Setup(const UTacSkinDefinition& InSkin, int32 Copies, bool bEquipped);
	const UTacSkinDefinition* GetSkin() const { return Skin; }

protected:
	virtual UWidget* Build() override;
	virtual void UpdateLook() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<const UTacSkinDefinition> Skin;

	UPROPERTY(Transient)
	TObjectPtr<UTacShape> Shape;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Swatch;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Weapon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Copies;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Pin;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Pips;
};

/**
 * The case opening: a pressure gauge whose needle spikes, swings and settles in the sector of the rarity that was
 * drawn, then the finish surfaces. The result is decided before the needle moves; the gauge only shows it.
 * Sector widths are presentation; the real odds are printed on the case.
 */
UCLASS()
class FPSGAMEUI_API UTacPressureGauge : public UTacWidget
{
	GENERATED_BODY()

public:
	/** Starts a new run towards the given rarity. */
	void Start(const TArray<float>& Odds, ETacRarity Result);
	/** Jumps to the end. */
	void Finish();
	bool IsSettled() const { return Time >= SettleTime; }
	/** 0 before the reveal, rising to 1 as the finish surfaces. */
	float GetReveal() const { return Reveal; }
	ETacRarity GetResult() const { return Result; }

	TFunction<void()> OnTick;

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	float GetNeedle() const;
	int32 TierAt(float Angle) const;

	/** Start angle of every sector plus the end of the last one, degrees from the left end of the dial (0..180). */
	TArray<float> Bounds;
	ETacRarity Result = ETacRarity::Ripple;
	float Target = 0.f;
	float Peak = 0.f;
	float Time = 0.f;
	float SettleTime = 3.f;
	float Reveal = 0.f;
	int32 LastMark = INDEX_NONE;
	bool bRunning = false;
};

/** Full-page overlay for one opening: gauge first, then the finish with what can be done with it. */
UCLASS()
class FPSGAMEUI_API UTacCaseOpening : public UTacWidget
{
	GENERATED_BODY()

public:
	void Start(const UTacCaseDefinition& Case, const FTacOwnedSkin& Item);

	TFunction<void(const UTacSkinDefinition&)> OnEquip;
	TFunction<void(const UTacCaseDefinition&)> OnAgain;
	TFunction<void()> OnClosed;

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void ShowCard();

	UPROPERTY(Transient)
	TObjectPtr<const UTacCaseDefinition> Case;

	UPROPERTY(Transient)
	TObjectPtr<const UTacSkinDefinition> Skin;

	UPROPERTY(Transient)
	TObjectPtr<UTacPressureGauge> Gauge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Heading;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Card;

	UPROPERTY(Transient)
	TObjectPtr<UTacShape> CardShape;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Tier;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Swatch;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Name;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Weapon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Flavour;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> Again;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> Equip;

	bool bCardShown = false;
	float CardTime = 0.f;
};

/**
 * Locker in the main menu: the finishes owned, filtered and sorted, with details and actions for the selected one, and
 * the cases that coins buy. Everything is stored on this computer (UTacLockerSubsystem).
 */
UCLASS()
class FPSGAMEUI_API UTacInventoryPage : public UTacMenuPage
{
	GENERATED_BODY()

public:
	virtual void Open() override;
	virtual void Close() override;

protected:
	virtual UWidget* Build() override;
	virtual void NativeDestruct() override;

private:
	enum class ETab : uint8 { Finishes, Cases };
	enum class ESort : uint8 { Newest, Rarity, Weapon };

	UWidget* BuildFinishes();
	UWidget* BuildCases();
	UWidget* MakeCaseCard(const UTacCaseDefinition& Case);
	void SelectTab(ETab NewTab);
	void SelectFilter(int32 Index);
	void Select(const UTacSkinDefinition* Skin);
	void Refresh();
	void RefreshGrid();
	void RefreshDetails();
	void RefreshCases();
	void OpenCase(const UTacCaseDefinition& Case);
	void ToggleEquip();
	void ScrapSelected();
	UTacLockerSubsystem* GetLocker() const;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> TabButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CoinText;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> FinishesView;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> CasesView;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> FilterButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTacChoice> SortChoice;

	UPROPERTY(Transient)
	TObjectPtr<UTacChoice> ShowChoice;

	/** Rows of tiles inside the scroll box. */
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> GridRows;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> EmptyText;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacSkinTile>> Tiles;

	//~ Details of the selected finish
	UPROPERTY(Transient)
	TObjectPtr<UWidget> Details;

	UPROPERTY(Transient)
	TObjectPtr<UImage> DetailSwatch;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailWeapon;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailTier;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailFacts;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> EquipButton;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> ScrapButton;

	//~ Cases
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> OpenButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> OpenNotes;

	UPROPERTY(Transient)
	TObjectPtr<UTacCaseOpening> Opening;

	UPROPERTY(Transient)
	TObjectPtr<const UTacSkinDefinition> Selected;

	ETab Tab = ETab::Finishes;
	int32 Filter = 0;
	double ScrapArmedUntil = 0.0;
	FDelegateHandle ChangedHandle;
};
