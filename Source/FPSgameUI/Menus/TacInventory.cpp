#include "Menus/TacInventory.h"

#include "Components/ScrollBox.h"
#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/TacPainter.h"
#include "Widgets/TacShape.h"

#define LOCTEXT_NAMESPACE "TacInventory"

namespace
{
	constexpr float TileWidth = 196.f;
	constexpr float TileHeight = 146.f;
	constexpr int32 TilesPerRow = 3;
	constexpr double ScrapConfirmTime = 3.0;

	/** Filters of the grid, in the order of their buttons. */
	struct FFilter
	{
		FText Name;
		TOptional<ETacItemCategory> Category;
	};
	const TArray<FFilter>& GetFilters()
	{
		static const TArray<FFilter> Filters = {
			{ LOCTEXT("All", "ALL"), {} }, { LOCTEXT("Sidearms", "SIDEARMS"), ETacItemCategory::Sidearm }, { LOCTEXT("SMGs", "SMGS"), ETacItemCategory::SMG },
			{ LOCTEXT("Shotguns", "SHOTGUNS"), ETacItemCategory::Shotgun }, { LOCTEXT("Rifles", "RIFLES"), ETacItemCategory::Rifle },
			{ LOCTEXT("Precision", "PRECISION"), ETacItemCategory::Precision }, { LOCTEXT("Knife", "KNIFE"), ETacItemCategory::Melee } };
		return Filters;
	}

	const UTacCosmeticsCatalog& Cosmetics()
	{
		return UTacContent::Get().GetCosmetics();
	}

	FText FormatOdds(float Chance)
	{
		FNumberFormattingOptions Options;
		Options.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(Chance < 0.1f ? 1 : 0);
		return FText::AsPercent(Chance, &Options);
	}

	/** Five marks, as many lit as the tier is high. Another way to read rarity than by colour alone. */
	void FillPips(UHorizontalBox& Box, ETacRarity Rarity, float Size, TFunctionRef<UImage*(float, float, const FLinearColor&)> MakeRule)
	{
		Box.ClearChildren();
		const int32 Lit = static_cast<int32>(Rarity) + 1;
		for (int32 Index = 0; Index < static_cast<int32>(ETacRarity::Count); ++Index)
		{
			UImage* Pip = MakeRule(Size * 0.55f, Size, Index < Lit ? TacStyle::GetRarityColor(Rarity) : TacStyle::WithAlpha(TacStyle::Rule, 0.6f));
			if (UHorizontalBoxSlot* PipSlot = Box.AddChildToHorizontalBox(Pip))
			{
				PipSlot->SetPadding(FMargin(0.f, 0.f, 2.f, 0.f));
				PipSlot->SetVerticalAlignment(VAlign_Center);
			}
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Tile
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacSkinTile::Build()
{
	Shape = Make<UTacShape>();
	Shape->SetCut(16.f);
	Swatch = MakeItemIcon(54.f);
	Name = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f);
	Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	Weapon = MakeText(FText::GetEmpty(), ETacFont::Body, 10.5f, TacStyle::TextDim);
	Copies = MakeText(FText::GetEmpty(), ETacFont::Strong, 10.f, TacStyle::TextDim);
	Pin = MakeGlyph(ETacGlyph::Check, 13.f, TacStyle::Accent);
	Pips = Make<UHorizontalBox>();

	UHorizontalBox* Top = Make<UHorizontalBox>();
	Add(Top, Pips);
	Add(Top, MakeSpace(1.f, 1.f), FMargin(), VAlign_Center, 1.f);
	Add(Top, Copies, FMargin(0.f, 0.f, 6.f, 0.f));
	Add(Top, Pin, FMargin(0.f, 0.f, 10.f, 0.f));

	UOverlay* Picture = Make<UOverlay>();
	Add(Picture, Swatch, HAlign_Center, VAlign_Center);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeSized(Top, 0.f, 16.f));
	Add(Column, MakeSized(Picture, 0.f, 64.f), FMargin(0.f, 2.f, 0.f, 4.f));
	Add(Column, Name);
	Add(Column, Weapon);

	UOverlay* Root = Make<UOverlay>();
	Add(Root, Shape);
	Add(Root, Column, HAlign_Fill, VAlign_Fill, FMargin(14.f, 9.f, 6.f, 8.f));
	return MakeSized(Root, TileWidth, TileHeight);
}

void UTacSkinTile::Setup(const UTacSkinDefinition& InSkin, int32 InCopies, bool bEquipped)
{
	Skin = &InSkin;
	SetSkinIcon(*Swatch, InSkin.Weapon, &InSkin, 54.f);
	Name->SetText(InSkin.DisplayName);
	Weapon->SetText(InSkin.Weapon ? InSkin.Weapon->DisplayName : FText::GetEmpty());
	Copies->SetText(InCopies > 1 ? FText::Format(LOCTEXT("Copies", "x{0}"), InCopies) : FText::GetEmpty());
	SetShown(*Pin, bEquipped);
	FillPips(*Pips, InSkin.Rarity, 9.f, [this](float W, float H, const FLinearColor& C) { return MakeRule(W, H, C); });
	UpdateLook();
}

void UTacSkinTile::UpdateLook()
{
	if (!Shape || !Skin)
	{
		return;
	}
	const FLinearColor Tier = TacStyle::GetRarityColor(Skin->Rarity, FPlatformTime::Seconds());
	Shape->SetFill(IsHot() ? TacStyle::PlateHover : TacStyle::PlateRaised);
	Shape->SetEdge(Tier, 4.f);
	Shape->SetGlow(TacStyle::WithAlpha(Tier, IsHot() || IsSelected() ? 0.3f : 0.16f));
	Shape->SetOutline(IsSelected() ? TacStyle::Accent : FLinearColor::Transparent);
}

void UTacSkinTile::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (Skin && Skin->Rarity == ETacRarity::Maelstrom)
	{
		UpdateLook();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Pressure gauge
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	constexpr float GaugeDelay = 0.5f;		// Unsealing.
	constexpr float GaugeRise = 1.0f;		// Spike to the peak.
	constexpr float GaugeSettle = 1.9f;		// Swinging into place.
	constexpr float RevealDelay = 0.35f;
}

UWidget* UTacPressureGauge::Build()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return MakeSized(MakeSpace(1.f, 1.f), 600.f, 360.f);
}

void UTacPressureGauge::Start(const TArray<float>& Odds, ETacRarity InResult)
{
	// Rare tiers get a minimum width so they can be seen at all.
	TArray<float> Widths;
	float Total = 0.f;
	for (const float Chance : Odds)
	{
		Widths.Add(Chance > 0.f ? FMath::Max(Chance, 0.075f) : 0.f);
		Total += Widths.Last();
	}
	Bounds.Reset();
	float Running = 0.f;
	for (const float Width : Widths)
	{
		Bounds.Add(Running);
		Running += Total > 0.f ? Width / Total * 180.f : 0.f;
	}
	Bounds.Add(180.f);

	Result = InResult;
	const int32 Tier = static_cast<int32>(Result);
	const float Low = Bounds.IsValidIndex(Tier) ? Bounds[Tier] : 0.f;
	const float High = Bounds.IsValidIndex(Tier + 1) ? Bounds[Tier + 1] : 180.f;
	Target = FMath::Lerp(Low, High, FMath::FRandRange(0.22f, 0.78f));
	Peak = FMath::Clamp(Target + FMath::FRandRange(28.f, 75.f), Target + 8.f, 178.f);
	Time = 0.f;
	SettleTime = GaugeDelay + GaugeRise + GaugeSettle;
	Reveal = 0.f;
	LastMark = INDEX_NONE;
	bRunning = true;
}

void UTacPressureGauge::Finish()
{
	Time = FMath::Max(Time, SettleTime);
}

float UTacPressureGauge::GetNeedle() const
{
	const float Run = Time - GaugeDelay;
	if (Run <= 0.f)
	{
		return 0.f;
	}
	if (Run < GaugeRise)
	{
		const float Alpha = 1.f - FMath::Pow(1.f - Run / GaugeRise, 3.f);
		return Peak * Alpha;
	}
	if (Time >= SettleTime)
	{
		return Target;
	}
	const float Swing = Run - GaugeRise;
	return FMath::Clamp(Target + (Peak - Target) * FMath::Exp(-2.4f * Swing) * FMath::Cos(7.f * Swing), 0.f, 180.f);
}

int32 UTacPressureGauge::TierAt(float Angle) const
{
	for (int32 Tier = 0; Tier + 1 < Bounds.Num(); ++Tier)
	{
		if (Angle < Bounds[Tier + 1] && Bounds[Tier + 1] > Bounds[Tier])
		{
			return Tier;
		}
	}
	return FMath::Max(0, Bounds.Num() - 2);
}

void UTacPressureGauge::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bRunning)
	{
		return;
	}
	Time += InDeltaTime;
	const int32 Mark = FMath::FloorToInt(GetNeedle() / 9.f);
	if (Mark != LastMark && Time < SettleTime)
	{
		LastMark = Mark;
		if (OnTick && Time > GaugeDelay)
		{
			OnTick();
		}
	}
	if (Time >= SettleTime + RevealDelay)
	{
		Reveal = FMath::Min(1.f, Reveal + InDeltaTime / 0.5f);
	}
}

int32 UTacPressureGauge::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FVector2f Center(Size.X * 0.5f, Size.Y - 64.f);
	const float Radius = FMath::Min(Size.X * 0.42f, Size.Y - 90.f);
	const float Fade = 1.f - Reveal;
	const double Clock = FPlatformTime::Seconds();

	if (Reveal > 0.f)
	{
		// The finish surfaces: rays and a ring in the colour of its tier, behind the card.
		const FLinearColor Tier = TacStyle::GetRarityColor(Result, Clock);
		const FVector2f Burst(Size.X * 0.5f, Size.Y * 0.5f);
		const float Turn = static_cast<float>(FMath::Fmod(Clock * 9.0, 360.0));
		for (int32 Ray = 0; Ray < 18; ++Ray)
		{
			Painter.Sector(Burst, 40.f, 260.f + 80.f * Reveal, Turn + Ray * 20.f, 7.f, TacStyle::WithAlpha(Tier, 0.10f * Reveal));
		}
		Painter.Raise();
		Painter.Arc(Burst, 120.f + 180.f * Reveal, 0.f, 360.f, TacStyle::WithAlpha(Tier, 0.5f * (1.f - Reveal)), 3.f);
		Painter.Raise();
	}
	if (Fade <= 0.f || Bounds.Num() < 2)
	{
		return Painter.GetLayer();
	}

	const float Needle = GetNeedle();
	const int32 Current = TierAt(Needle);
	const auto Screen = [](float Degrees) { return 180.f + Degrees; };		// 0 = left end, 180 = right end, through the top.
	const auto Direction = [](float ScreenDegrees) { const float A = FMath::DegreesToRadians(ScreenDegrees); return FVector2f(FMath::Cos(A), FMath::Sin(A)); };

	// Dial face.
	Painter.Sector(Center, 0.f, Radius + 34.f, 180.f, 180.f, TacStyle::WithAlpha(TacStyle::PlateRaised, 0.9f * Fade));
	Painter.Raise();
	for (int32 Tier = 0; Tier + 1 < Bounds.Num(); ++Tier)
	{
		const float Sweep = Bounds[Tier + 1] - Bounds[Tier];
		if (Sweep <= 0.f)
		{
			continue;
		}
		const FLinearColor Color = TacStyle::GetRarityColor(static_cast<ETacRarity>(Tier), Clock);
		const bool bLit = Tier == Current && Time > GaugeDelay;
		Painter.Sector(Center, Radius - 40.f, Radius - 6.f, Screen(Bounds[Tier]) + 0.6f, Sweep - 1.2f, TacStyle::WithAlpha(Color, (bLit ? 0.95f : 0.32f) * Fade));
	}
	Painter.Raise();

	// Marks every 9 degrees, long ones at the borders of the tiers.
	for (int32 Mark = 0; Mark <= 20; ++Mark)
	{
		const FVector2f Along = Direction(Screen(Mark * 9.f));
		Painter.Line(Center + Along * (Radius + 2.f), Center + Along * (Radius + 12.f), TacStyle::WithAlpha(TacStyle::Rule, Fade), 1.f);
	}
	const FSlateFontInfo LabelFont = TacStyle::GetFont(ETacFont::Label, 9.f);
	for (int32 Tier = 0; Tier + 1 < Bounds.Num(); ++Tier)
	{
		if (Bounds[Tier + 1] <= Bounds[Tier])
		{
			continue;
		}
		const FVector2f Edge = Direction(Screen(Bounds[Tier]));
		Painter.Line(Center + Edge * (Radius - 44.f), Center + Edge * (Radius + 18.f), TacStyle::WithAlpha(TacStyle::Text, 0.8f * Fade), 2.f);
		const FVector2f Middle = Direction(Screen((Bounds[Tier] + Bounds[Tier + 1]) * 0.5f));
		const FText Label = TacCosmetics::GetRarityName(static_cast<ETacRarity>(Tier));
		Painter.Text(FText::FromString(Label.ToString().ToUpper()), Center + Middle * (Radius + 30.f), LabelFont,
			TacStyle::WithAlpha(TacStyle::GetRarityColor(static_cast<ETacRarity>(Tier), Clock), Fade), FVector2f(0.5f, 0.5f));
	}
	Painter.Raise();

	// Needle and hub.
	const FVector2f Point = Direction(Screen(Needle));
	Painter.Line(Center - Point * 18.f, Center + Point * (Radius - 2.f), TacStyle::WithAlpha(TacStyle::Text, Fade), 3.f);
	Painter.Raise();
	Painter.Sector(Center, 0.f, 15.f, 0.f, 360.f, TacStyle::WithAlpha(TacStyle::PlateHover, Fade));
	Painter.Raise();
	Painter.Sector(Center, 0.f, 6.f, 0.f, 360.f, TacStyle::WithAlpha(TacStyle::Accent, Fade));
	Painter.Raise();

	// Reading below the hub.
	const ETacRarity Reading = static_cast<ETacRarity>(Current);
	const FText Name = Time > GaugeDelay ? FText::FromString(TacCosmetics::GetRarityName(Reading).ToString().ToUpper()) : LOCTEXT("Sealed", "UNSEALING");
	Painter.Text(Name, Center + FVector2f(0.f, 40.f), TacStyle::GetFont(ETacFont::Display, 26.f),
		TacStyle::WithAlpha(Time > GaugeDelay ? TacStyle::GetRarityColor(Reading, Clock) : TacStyle::TextDim, Fade), FVector2f(0.5f, 0.5f));
	return Painter.GetLayer();
}

// ---------------------------------------------------------------------------------------------------------------------
// Opening overlay
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacCaseOpening::Build()
{
	Heading = MakeText(FText::GetEmpty(), ETacFont::Label, 11.f, TacStyle::TextDim, ETextJustify::Center);
	Gauge = Make<UTacPressureGauge>();
	Gauge->OnTick = [this]()
	{
		UGameplayStatics::PlaySound2D(this, Cosmetics().TickSound, 0.7f);
	};

	CardShape = Make<UTacShape>();
	CardShape->SetCut(26.f);
	Tier = MakeText(FText::GetEmpty(), ETacFont::Label, 12.f, TacStyle::Text, ETextJustify::Center);
	Swatch = MakeItemIcon(112.f);
	Name = MakeText(FText::GetEmpty(), ETacFont::Display, 32.f, TacStyle::Text, ETextJustify::Center);
	Weapon = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f, TacStyle::TextDim, ETextJustify::Center);
	Flavour = MakeParagraph(FText::GetEmpty(), 12.f, 420.f);
	Flavour->SetJustification(ETextJustify::Center);

	Equip = Make<UTacButton>();
	Equip->SetLabel(LOCTEXT("EquipNow", "EQUIP"));
	Equip->SetPrimary(true);
	Equip->SetFontSize(14.f);
	Equip->OnPressed = [this]()
	{
		if (Skin && OnEquip)
		{
			OnEquip(*Skin);
			Equip->SetLabel(LOCTEXT("Equipped", "EQUIPPED"));
			Equip->SetInteractive(false);
		}
	};
	Again = Make<UTacButton>();
	Again->SetFontSize(14.f);
	Again->OnPressed = [this]()
	{
		if (Case && OnAgain)
		{
			OnAgain(*Case);
		}
	};
	UTacButton* Done = Make<UTacButton>();
	Done->SetLabel(LOCTEXT("Done", "DONE"));
	Done->SetFontSize(14.f);
	Done->OnPressed = [this]()
	{
		if (OnClosed)
		{
			OnClosed();
		}
	};
	UHorizontalBox* Actions = Make<UHorizontalBox>();
	Add(Actions, MakeSized(Equip, 0.f, 44.f), FMargin(0.f, 0.f, 6.f, 0.f), VAlign_Center, 0.9f);
	Add(Actions, MakeSized(Again, 0.f, 44.f), FMargin(0.f, 0.f, 6.f, 0.f), VAlign_Center, 1.7f);
	Add(Actions, MakeSized(Done, 0.f, 44.f), FMargin(), VAlign_Center, 0.8f);

	UOverlay* Picture = Make<UOverlay>();
	Add(Picture, Swatch, HAlign_Center, VAlign_Center);
	UVerticalBox* Lines = Make<UVerticalBox>();
	Add(Lines, Tier, FMargin(0.f, 0.f, 0.f, 6.f), HAlign_Center);
	Add(Lines, MakeSized(Picture, 0.f, 130.f));
	Add(Lines, Name, FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);
	Add(Lines, Weapon, FMargin(0.f, 0.f, 0.f, 10.f), HAlign_Center);
	Add(Lines, Flavour, FMargin(0.f, 0.f, 0.f, 18.f), HAlign_Center);
	Add(Lines, Actions);
	UOverlay* CardRoot = Make<UOverlay>();
	Add(CardRoot, CardShape);
	Add(CardRoot, Lines, HAlign_Fill, VAlign_Fill, FMargin(30.f, 22.f, 26.f, 24.f));
	Card = MakeSized(CardRoot, 520.f, 0.f);
	Card->SetRenderTransformPivot(FVector2D(0.5, 0.5));

	UOverlay* Stage = Make<UOverlay>();
	Add(Stage, Gauge, HAlign_Center, VAlign_Center);
	Add(Stage, Card, HAlign_Center, VAlign_Center);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Heading, FMargin(0.f, 0.f, 0.f, 8.f), HAlign_Center);
	Add(Column, Stage, FMargin(), HAlign_Fill, 1.f);
	Add(Column, MakeText(LOCTEXT("SkipHint", "Click to skip"), ETacFont::Body, 10.f, TacStyle::TextFaint, ETextJustify::Center), FMargin(0.f, 6.f, 0.f, 0.f), HAlign_Center);

	UOverlay* Root = Make<UOverlay>();
	Add(Root, MakeRule(1.f, 1.f, TacStyle::WithAlpha(TacStyle::PlateSolid, 1.f)));
	Add(Root, Column, HAlign_Fill, VAlign_Fill, FMargin(32.f, 26.f));
	return Root;
}

void UTacCaseOpening::Start(const UTacCaseDefinition& InCase, const FTacOwnedSkin& Item)
{
	Case = &InCase;
	Skin = Cosmetics().FindSkin(Item.Skin);
	Heading->SetText(FText::Format(LOCTEXT("Opening", "OPENING {0}"), InCase.DisplayName));
	Gauge->Start(InCase.GetOdds(), Skin ? Skin->Rarity : ETacRarity::Ripple);
	SetShown(*Card, false);
	bCardShown = false;
	CardTime = 0.f;
	UGameplayStatics::PlaySound2D(this, Cosmetics().UnsealSound);
}

void UTacCaseOpening::ShowCard()
{
	bCardShown = true;
	CardTime = 0.f;
	if (!Skin)
	{
		return;
	}
	const FLinearColor Color = TacStyle::GetRarityColor(Skin->Rarity);
	CardShape->SetFill(TacStyle::PlateRaised);
	CardShape->SetEdge(Color, 6.f);
	CardShape->SetGlow(TacStyle::WithAlpha(Color, 0.22f));
	Tier->SetText(FText::Format(LOCTEXT("TierLine", "{0}  ·  {1}"), FText::FromString(TacCosmetics::GetRarityName(Skin->Rarity).ToString().ToUpper()), Case ? Case->DisplayName : FText::GetEmpty()));
	Tier->SetColorAndOpacity(FSlateColor(Color));
	SetSkinIcon(*Swatch, Skin->Weapon, Skin, 112.f);
	Name->SetText(Skin->DisplayName);
	Weapon->SetText(Skin->Weapon ? Skin->Weapon->DisplayName : FText::GetEmpty());
	Flavour->SetText(Skin->Description);

	const UTacLockerSubsystem* Locker = UTacLockerSubsystem::Get(this);
	const bool bEquipped = Locker && Skin->Weapon && Locker->GetEquippedSkin(*Skin->Weapon) == Skin;
	Equip->SetLabel(bEquipped ? LOCTEXT("Equipped", "EQUIPPED") : LOCTEXT("EquipNow", "EQUIP"));
	Equip->SetInteractive(!bEquipped);
	const int32 Price = Case ? Case->Price : 0;
	Again->SetLabel(FText::Format(LOCTEXT("Again", "OPEN ANOTHER · {0}"), Price));
	Again->SetNote(LOCTEXT("AgainNote", "coins"));
	Again->SetInteractive(Locker && Locker->GetLocker().GetCoins() >= Price);

	SetShown(*Card, true);
	const int32 Rank = static_cast<int32>(Skin->Rarity);
	const TArray<TObjectPtr<USoundBase>>& Reveals = Cosmetics().RevealSounds;
	UGameplayStatics::PlaySound2D(this, Reveals.IsValidIndex(Rank) ? Reveals[Rank].Get() : nullptr);
}

void UTacCaseOpening::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (!bCardShown && Gauge->GetReveal() > 0.f)
	{
		ShowCard();
	}
	if (bCardShown)
	{
		// Rises out of the gauge: a little small and transparent at first.
		CardTime += InDeltaTime;
		const float Alpha = FMath::Clamp(CardTime / 0.35f, 0.f, 1.f);
		const float Ease = 1.f - FMath::Square(1.f - Alpha);
		Card->SetRenderOpacity(Ease);
		Card->SetRenderScale(FVector2D(0.86 + 0.14 * Ease));
	}
}

FReply UTacCaseOpening::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bCardShown)
	{
		Gauge->Finish();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

// ---------------------------------------------------------------------------------------------------------------------
// Page
// ---------------------------------------------------------------------------------------------------------------------

UTacLockerSubsystem* UTacInventoryPage::GetLocker() const
{
	return UTacLockerSubsystem::Get(this);
}

UWidget* UTacInventoryPage::Build()
{
	UHorizontalBox* Tabs = Make<UHorizontalBox>();
	const FText TabNames[] = { LOCTEXT("TabFinishes", "FINISHES"), LOCTEXT("TabCases", "CASES") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(TabNames); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(TabNames[Index]);
		Button->SetFontSize(16.f);
		Button->OnPressed = [this, Index]() { SelectTab(static_cast<ETab>(Index)); };
		TabButtons.Add(Button);
		Add(Tabs, MakeSized(Button, 170.f, 40.f), FMargin(0.f, 0.f, 6.f, 0.f));
	}
	CoinText = MakeText(FText::GetEmpty(), ETacFont::Display, 26.f, TacStyle::Amber);
	UHorizontalBox* Wallet = Make<UHorizontalBox>();
	Add(Wallet, MakeGlyph(ETacGlyph::Coin, 26.f, TacStyle::Amber), FMargin(0.f, 0.f, 10.f, 0.f));
	Add(Wallet, CoinText);
	UHorizontalBox* Top = Make<UHorizontalBox>();
	Add(Top, Tabs, FMargin(), VAlign_Center, 1.f);
	Add(Top, Wallet);

	FinishesView = BuildFinishes();
	CasesView = BuildCases();
	UOverlay* Views = Make<UOverlay>();
	Add(Views, FinishesView);
	Add(Views, CasesView);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Top, FMargin(0.f, 0.f, 0.f, 14.f));
	Add(Column, Views, FMargin(), HAlign_Fill, 1.f);

	Opening = Make<UTacCaseOpening>();
	Opening->OnEquip = [this](const UTacSkinDefinition& Skin)
	{
		if (UTacLockerSubsystem* Locker = GetLocker())
		{
			Locker->Equip(Skin);
		}
	};
	Opening->OnAgain = [this](const UTacCaseDefinition& Case) { OpenCase(Case); };
	Opening->OnClosed = [this]()
	{
		SetShown(*Opening, false);
		Refresh();
	};

	UOverlay* Root = Make<UOverlay>();
	Add(Root, MakePage(LOCTEXT("Title", "INVENTORY"), LOCTEXT("Subtitle", "Weapon finishes and cases. Stored on this computer only."), Column));
	Add(Root, Opening);
	SetShown(*Opening, false);
	return Root;
}

UWidget* UTacInventoryPage::BuildFinishes()
{
	// Filters and order on the left.
	UVerticalBox* Filters = Make<UVerticalBox>();
	Add(Filters, MakeSection(LOCTEXT("Weapons", "WEAPON")), FMargin(0.f, 0.f, 0.f, 6.f));
	for (int32 Index = 0; Index < GetFilters().Num(); ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(GetFilters()[Index].Name);
		Button->SetFontSize(13.f);
		Button->OnPressed = [this, Index]() { SelectFilter(Index); };
		FilterButtons.Add(Button);
		Add(Filters, Button, FMargin(0.f, 0.f, 0.f, 3.f));
	}
	SortChoice = Make<UTacChoice>();
	SortChoice->SetOptions({ LOCTEXT("Newest", "Newest"), LOCTEXT("Rarest", "Rarest"), LOCTEXT("ByWeapon", "Weapon") }, 0);
	SortChoice->OnChanged = [this](int32) { RefreshGrid(); };
	ShowChoice = Make<UTacChoice>();
	ShowChoice->SetOptions({ LOCTEXT("ShowAll", "Everything"), LOCTEXT("ShowEquipped", "Equipped") }, 0);
	ShowChoice->OnChanged = [this](int32) { RefreshGrid(); };
	Add(Filters, MakeSection(LOCTEXT("Order", "ORDER")), FMargin(0.f, 16.f, 0.f, 6.f));
	Add(Filters, SortChoice);
	Add(Filters, MakeSection(LOCTEXT("Show", "SHOW")), FMargin(0.f, 12.f, 0.f, 6.f));
	Add(Filters, ShowChoice);

	// Grid in the middle.
	UScrollBox* Scroll = Make<UScrollBox>();
	Scroll->SetScrollbarThickness(FVector2D(5.0, 5.0));
	UVerticalBox* Rows = Make<UVerticalBox>();
	Scroll->AddChild(Rows);
	EmptyText = MakeParagraph(FText::GetEmpty(), 13.f, 560.f, TacStyle::TextDim);
	UOverlay* Middle = Make<UOverlay>();
	Add(Middle, Scroll);
	Add(Middle, EmptyText, HAlign_Left, VAlign_Top, FMargin(4.f, 6.f, 0.f, 0.f));
	GridRows = Rows;

	// Details on the right.
	DetailSwatch = MakeItemIcon(92.f);
	DetailTier = MakeText(FText::GetEmpty(), ETacFont::Label, 11.f);
	DetailName = MakeText(FText::GetEmpty(), ETacFont::Display, 26.f);
	DetailName->SetAutoWrapText(true);
	DetailWeapon = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f, TacStyle::TextDim);
	DetailText = MakeParagraph(FText::GetEmpty(), 12.f, 262.f);
	DetailFacts = MakeParagraph(FText::GetEmpty(), 11.f, 262.f, TacStyle::TextFaint);
	EquipButton = Make<UTacButton>();
	EquipButton->SetPrimary(true);
	EquipButton->SetFontSize(15.f);
	EquipButton->OnPressed = [this]() { ToggleEquip(); };
	ScrapButton = Make<UTacButton>();
	ScrapButton->SetFontSize(12.f);
	ScrapButton->OnPressed = [this]() { ScrapSelected(); };

	UOverlay* Picture = Make<UOverlay>();
	Add(Picture, MakeHatch(TacStyle::WithAlpha(TacStyle::Rule, 0.16f)));
	Add(Picture, DetailSwatch, HAlign_Center, VAlign_Center);
	UVerticalBox* DetailColumn = Make<UVerticalBox>();
	Add(DetailColumn, MakeSized(Picture, 0.f, 120.f), FMargin(0.f, 0.f, 0.f, 12.f));
	Add(DetailColumn, DetailTier);
	Add(DetailColumn, DetailName, FMargin(0.f, 2.f, 0.f, 0.f));
	Add(DetailColumn, DetailWeapon, FMargin(0.f, 0.f, 0.f, 10.f));
	Add(DetailColumn, DetailText, FMargin(0.f, 0.f, 0.f, 10.f));
	Add(DetailColumn, DetailFacts);
	Add(DetailColumn, MakeSpace(1.f, 1.f), FMargin(), HAlign_Fill, 1.f);
	Add(DetailColumn, MakeSized(EquipButton, 0.f, 48.f), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(DetailColumn, MakeSized(ScrapButton, 0.f, 36.f));
	Details = MakePlate(DetailColumn, TacStyle::PlateRaised, FMargin(16.f, 14.f));

	UHorizontalBox* Columns = Make<UHorizontalBox>();
	Add(Columns, MakeSized(Filters, 150.f, 0.f), FMargin(0.f, 0.f, 18.f, 0.f), VAlign_Fill);
	Add(Columns, Middle, FMargin(0.f, 0.f, 18.f, 0.f), VAlign_Fill, 1.f);
	Add(Columns, MakeSized(Details, 298.f, 0.f), FMargin(), VAlign_Fill);
	return Columns;
}

UWidget* UTacInventoryPage::MakeCaseCard(const UTacCaseDefinition& Case)
{
	const TArray<float> Odds = Case.GetOdds();
	UTacShape* Shape = Make<UTacShape>();
	Shape->SetCut(24.f);
	Shape->SetFill(TacStyle::PlateRaised);
	Shape->SetEdge(Case.Color, 6.f);
	Shape->SetGlow(TacStyle::WithAlpha(Case.Color, 0.12f));

	UHorizontalBox* Header = Make<UHorizontalBox>();
	Add(Header, MakeGlyph(ETacGlyph::Case, 58.f, Case.Color), FMargin(0.f, 0.f, 16.f, 0.f), VAlign_Top);
	UVerticalBox* Title = Make<UVerticalBox>();
	Add(Title, MakeText(Case.DisplayName, ETacFont::Display, 22.f));
	Add(Title, MakeParagraph(Case.Description, 12.f, 380.f));
	Add(Header, Title, FMargin(), VAlign_Center, 1.f);

	// Odds, exactly as used when the case is opened.
	UVerticalBox* OddsList = Make<UVerticalBox>();
	for (int32 Tier = static_cast<int32>(ETacRarity::Count) - 1; Tier >= 0; --Tier)
	{
		const ETacRarity Rarity = static_cast<ETacRarity>(Tier);
		int32 Count = 0;
		for (const UTacSkinDefinition* Skin : Case.Skins)
		{
			Count += Skin && Skin->Rarity == Rarity ? 1 : 0;
		}
		if (Count == 0)
		{
			continue;
		}
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, MakeRule(4.f, 14.f, TacStyle::GetRarityColor(Rarity)), FMargin(0.f, 0.f, 10.f, 0.f));
		Add(Row, MakeSized(MakeText(TacCosmetics::GetRarityName(Rarity), ETacFont::Strong, 12.f), 92.f, 0.f));
		Add(Row, MakeText(FText::Format(LOCTEXT("FinishCount", "{0} {0}|plural(one=finish,other=finishes)"), Count), ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(), VAlign_Center, 1.f);
		Add(Row, MakeText(FormatOdds(Odds.IsValidIndex(Tier) ? Odds[Tier] : 0.f), ETacFont::Display, 13.f, TacStyle::Text, ETextJustify::Right));
		Add(OddsList, Row, FMargin(0.f, 0.f, 0.f, 4.f));
	}

	// Every finish inside, rarest first.
	TArray<const UTacSkinDefinition*> Contents;
	for (const UTacSkinDefinition* Skin : Case.Skins)
	{
		if (Skin)
		{
			Contents.Add(Skin);
		}
	}
	Contents.StableSort([](const UTacSkinDefinition& A, const UTacSkinDefinition& B) { return A.Rarity > B.Rarity; });
	UVerticalBox* ContentRows = Make<UVerticalBox>();
	UHorizontalBox* Line = nullptr;
	for (int32 Index = 0; Index < Contents.Num(); ++Index)
	{
		if (Index % 4 == 0)
		{
			Line = Make<UHorizontalBox>();
			Add(ContentRows, Line, FMargin(0.f, 0.f, 0.f, 4.f));
		}
		UImage* Picture = MakeItemIcon(28.f);
		SetSkinIcon(*Picture, Contents[Index]->Weapon, Contents[Index], 28.f);
		UTacShape* Back = Make<UTacShape>();
		Back->SetCut(8.f);
		Back->SetFill(TacStyle::WithAlpha(TacStyle::PlateSolid, 0.8f));
		Back->SetEdge(TacStyle::GetRarityColor(Contents[Index]->Rarity), 3.f);
		UOverlay* Cell = Make<UOverlay>();
		Add(Cell, Back);
		Add(Cell, Picture, HAlign_Center, VAlign_Center);
		Cell->SetToolTipText(FText::Format(LOCTEXT("Tooltip", "{0} | {1}"), Contents[Index]->Weapon ? Contents[Index]->Weapon->DisplayName : FText::GetEmpty(), Contents[Index]->DisplayName));
		Add(Line, MakeSized(Cell, 112.f, 40.f), FMargin(0.f, 0.f, 4.f, 0.f));
	}

	UTacButton* OpenButton = Make<UTacButton>();
	OpenButton->SetLabel(FText::Format(LOCTEXT("Open", "OPEN  ·  {0}"), TacStyle::FormatCoins(Case.Price)));
	OpenButton->SetPrimary(true);
	OpenButton->SetFontSize(17.f);
	OpenButton->OnPressed = [this, CasePtr = &Case]() { OpenCase(*CasePtr); };
	OpenButtons.Add(OpenButton);
	UTextBlock* Note = MakeText(FText::GetEmpty(), ETacFont::Body, 11.f, TacStyle::Amber);
	OpenNotes.Add(Note);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Header, FMargin(0.f, 0.f, 0.f, 14.f));
	Add(Column, MakeSection(LOCTEXT("OddsTitle", "ODDS PER OPENING")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Column, OddsList, FMargin(0.f, 0.f, 0.f, 10.f));
	Add(Column, MakeSection(LOCTEXT("Contents", "CONTENTS")), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Column, ContentRows);
	Add(Column, MakeSpace(1.f, 1.f), FMargin(), HAlign_Fill, 1.f);
	Add(Column, MakeSized(OpenButton, 0.f, 52.f));
	Add(Column, Note, FMargin(0.f, 6.f, 0.f, 0.f));

	UOverlay* Root = Make<UOverlay>();
	Add(Root, Shape);
	Add(Root, Column, HAlign_Fill, VAlign_Fill, FMargin(26.f, 20.f, 22.f, 18.f));
	return Root;
}

UWidget* UTacInventoryPage::BuildCases()
{
	UHorizontalBox* Cards = Make<UHorizontalBox>();
	for (const UTacCaseDefinition* Case : Cosmetics().Cases)
	{
		if (Case)
		{
			Add(Cards, MakeCaseCard(*Case), FMargin(0.f, 0.f, Cards->GetChildrenCount() > 0 ? 0.f : 20.f, 0.f), VAlign_Fill, 1.f);
		}
	}
	const UTacCosmeticsCatalog& Rules = Cosmetics();
	const FText Earning = FText::Format(LOCTEXT("Earning", "Every round you play earns {0} coins, plus {1} for each elimination, up to {2}. "
		"Coins only come from playing: they cannot be bought. No online service is connected, so coins and finishes are kept in a file on this computer."),
		Rules.RoundCoins, Rules.CoinsPerKill, Rules.MaxRoundCoins);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Cards, FMargin(), HAlign_Fill, 1.f);
	Add(Column, MakeParagraph(Earning, 11.5f, 1080.f, TacStyle::TextFaint), FMargin(0.f, 12.f, 0.f, 0.f));
	return Column;
}

void UTacInventoryPage::Open()
{
	if (UTacLockerSubsystem* Locker = GetLocker(); Locker && !ChangedHandle.IsValid())
	{
		ChangedHandle = Locker->OnChanged.AddUObject(this, &UTacInventoryPage::Refresh);
	}
	SetShown(*Opening, false);
	SelectTab(Tab);
	SelectFilter(Filter);
}

void UTacInventoryPage::Close()
{
	if (UTacLockerSubsystem* Locker = GetLocker())
	{
		Locker->OnChanged.Remove(ChangedHandle);
	}
	ChangedHandle.Reset();
}

void UTacInventoryPage::NativeDestruct()
{
	Close();
	Super::NativeDestruct();
}

void UTacInventoryPage::SelectTab(ETab NewTab)
{
	Tab = NewTab;
	for (int32 Index = 0; Index < TabButtons.Num(); ++Index)
	{
		TabButtons[Index]->SetSelected(Index == static_cast<int32>(Tab));
	}
	SetShown(*FinishesView, Tab == ETab::Finishes);
	SetShown(*CasesView, Tab == ETab::Cases);
	Refresh();
}

void UTacInventoryPage::SelectFilter(int32 Index)
{
	Filter = FMath::Clamp(Index, 0, GetFilters().Num() - 1);
	for (int32 Button = 0; Button < FilterButtons.Num(); ++Button)
	{
		FilterButtons[Button]->SetSelected(Button == Filter);
	}
	RefreshGrid();
}

void UTacInventoryPage::Refresh()
{
	const UTacLockerSubsystem* Locker = GetLocker();
	CoinText->SetText(FText::AsNumber(Locker ? Locker->GetLocker().GetCoins() : 0));
	RefreshGrid();
	RefreshCases();
}

void UTacInventoryPage::RefreshGrid()
{
	const UTacLockerSubsystem* Locker = GetLocker();
	if (!Locker || !GridRows)
	{
		return;
	}
	const FTacLocker& Data = Locker->GetLocker();

	// One entry per finish, newest copy first.
	struct FEntry
	{
		const UTacSkinDefinition* Skin = nullptr;
		int32 Copies = 0;
		FDateTime Newest;
		bool bEquipped = false;
	};
	TArray<FEntry> Entries;
	const TOptional<ETacItemCategory>& Category = GetFilters()[Filter].Category;
	for (const FTacOwnedSkin& Item : Data.GetData().Items)
	{
		const UTacSkinDefinition* Skin = Cosmetics().FindSkin(Item.Skin);
		if (!Skin || !Skin->Weapon || (Category.IsSet() && Skin->Weapon->Category != Category.GetValue()))
		{
			continue;
		}
		FEntry* Entry = Entries.FindByPredicate([Skin](const FEntry& E) { return E.Skin == Skin; });
		if (!Entry)
		{
			Entry = &Entries.AddDefaulted_GetRef();
			Entry->Skin = Skin;
			Entry->bEquipped = Data.GetEquipped(*Skin->Weapon) == Skin->GetFName();
		}
		++Entry->Copies;
		Entry->Newest = FMath::Max(Entry->Newest, Item.AcquiredUtc);
	}
	if (ShowChoice->GetIndex() == 1)
	{
		Entries.RemoveAll([](const FEntry& Entry) { return !Entry.bEquipped; });
	}
	switch (static_cast<ESort>(SortChoice->GetIndex()))
	{
	case ESort::Rarity:
		Entries.StableSort([](const FEntry& A, const FEntry& B) { return A.Skin->Rarity != B.Skin->Rarity ? A.Skin->Rarity > B.Skin->Rarity : A.Newest > B.Newest; });
		break;
	case ESort::Weapon:
		Entries.StableSort([](const FEntry& A, const FEntry& B)
		{
			const int32 Order = A.Skin->Weapon->DisplayName.CompareTo(B.Skin->Weapon->DisplayName);
			return Order != 0 ? Order < 0 : A.Skin->Rarity > B.Skin->Rarity;
		});
		break;
	default:
		Entries.StableSort([](const FEntry& A, const FEntry& B) { return A.Newest > B.Newest; });
		break;
	}

	GridRows->ClearChildren();
	Tiles.Reset();
	UHorizontalBox* Row = nullptr;
	for (const FEntry& Entry : Entries)
	{
		if (Tiles.Num() % TilesPerRow == 0)
		{
			Row = Make<UHorizontalBox>();
			Add(GridRows, Row, FMargin(0.f, 0.f, 0.f, 10.f));
		}
		UTacSkinTile* Tile = Make<UTacSkinTile>();
		Tile->Setup(*Entry.Skin, Entry.Copies, Entry.bEquipped);
		Tile->SetSelected(Entry.Skin == Selected);
		Tile->OnPressed = [this, Skin = Entry.Skin]() { Select(Skin); };
		Tiles.Add(Tile);
		Add(Row, Tile, FMargin(0.f, 0.f, 10.f, 0.f));
	}

	const bool bOwnsAny = Data.GetData().Items.Num() > 0;
	SetShown(*EmptyText, Entries.Num() == 0);
	EmptyText->SetText(bOwnsAny ? LOCTEXT("NoneHere", "Nothing here with these filters.")
		: FText::Format(LOCTEXT("NoneYet", "No finishes yet. Every round you play earns {0} to {1} coins, more for eliminations. A case costs {2} coins and holds one random finish: open one on the CASES tab."),
			Cosmetics().RoundCoins, Cosmetics().MaxRoundCoins, Cosmetics().Cases.Num() > 0 && Cosmetics().Cases[0] ? Cosmetics().Cases[0]->Price : 50));

	// Keep the selection if it is still there, otherwise take the first tile.
	if (!Entries.ContainsByPredicate([this](const FEntry& Entry) { return Entry.Skin == Selected; }))
	{
		Selected = Entries.Num() > 0 ? Entries[0].Skin : nullptr;
		for (UTacSkinTile* Tile : Tiles)
		{
			Tile->SetSelected(Tile->GetSkin() == Selected);
		}
	}
	RefreshDetails();
}

void UTacInventoryPage::Select(const UTacSkinDefinition* Skin)
{
	Selected = Skin;
	ScrapArmedUntil = 0.0;
	for (UTacSkinTile* Tile : Tiles)
	{
		Tile->SetSelected(Tile->GetSkin() == Selected);
	}
	RefreshDetails();
}

void UTacInventoryPage::RefreshDetails()
{
	const UTacLockerSubsystem* Locker = GetLocker();
	SetShown(*Details, Selected != nullptr && Locker != nullptr);
	if (!Selected || !Locker || !Selected->Weapon)
	{
		return;
	}
	const FTacLocker& Data = Locker->GetLocker();
	const FLinearColor Color = TacStyle::GetRarityColor(Selected->Rarity);
	SetSkinIcon(*DetailSwatch, Selected->Weapon, Selected, 92.f);
	DetailTier->SetText(FText::FromString(TacCosmetics::GetRarityName(Selected->Rarity).ToString().ToUpper()));
	DetailTier->SetColorAndOpacity(FSlateColor(Color));
	DetailName->SetText(Selected->DisplayName);
	DetailWeapon->SetText(Selected->Weapon->DisplayName);
	DetailText->SetText(Selected->Description);

	const int32 Copies = Data.CountOwned(Selected->GetFName());
	const FTacOwnedSkin* First = Data.GetData().Items.FindByPredicate([this](const FTacOwnedSkin& Item) { return Item.Skin == Selected->GetFName(); });
	const UTacCaseDefinition* From = First ? Cosmetics().FindCase(First->FromCase) : nullptr;
	DetailFacts->SetText(FText::Format(LOCTEXT("Facts", "{0} {0}|plural(one=copy,other=copies) owned.{1}"), Copies,
		From ? FText::Format(LOCTEXT("From", " First one from the {0}, {1}."), From->DisplayName, FText::AsDate(First->AcquiredUtc)) : FText::GetEmpty()));

	const bool bEquipped = Data.GetEquipped(*Selected->Weapon) == Selected->GetFName();
	EquipButton->SetLabel(bEquipped ? FText::Format(LOCTEXT("Unequip", "TAKE OFF {0}"), Selected->Weapon->DisplayName)
		: FText::Format(LOCTEXT("Equip", "EQUIP ON {0}"), Selected->Weapon->DisplayName));
	const int32 Value = Cosmetics().GetScrapValue(Selected->Rarity);
	const bool bArmed = GetWorld() && GetWorld()->GetRealTimeSeconds() < ScrapArmedUntil;
	ScrapButton->SetLabel(bArmed ? FText::Format(LOCTEXT("ScrapConfirm", "CLICK AGAIN TO SCRAP ONE FOR {0}"), TacStyle::FormatCoins(Value))
		: FText::Format(LOCTEXT("Scrap", "SCRAP ONE FOR {0}"), TacStyle::FormatCoins(Value)));
}

void UTacInventoryPage::RefreshCases()
{
	const UTacLockerSubsystem* Locker = GetLocker();
	const int32 Coins = Locker ? Locker->GetLocker().GetCoins() : 0;
	int32 Index = 0;
	for (const UTacCaseDefinition* Case : Cosmetics().Cases)
	{
		if (!Case || !OpenButtons.IsValidIndex(Index))
		{
			continue;
		}
		const bool bAffordable = Coins >= Case->Price;
		OpenButtons[Index]->SetInteractive(bAffordable);
		OpenNotes[Index]->SetText(bAffordable ? FText::GetEmpty()
			: FText::Format(LOCTEXT("NeedMore", "{0} more needed: about {1} more rounds."), Case->Price - Coins, FMath::DivideAndRoundUp(Case->Price - Coins, 8)));
		++Index;
	}
}

void UTacInventoryPage::OpenCase(const UTacCaseDefinition& Case)
{
	UTacLockerSubsystem* Locker = GetLocker();
	FTacOwnedSkin Item;
	if (!Locker || Locker->OpenCase(Case, Item) != ETacUnboxResult::Success)
	{
		PlayDenied();
		return;
	}
	Selected = Cosmetics().FindSkin(Item.Skin);
	// Visible, not just shown: the overlay catches every click, so nothing beneath it can be pressed.
	Opening->SetVisibility(ESlateVisibility::Visible);
	Opening->Start(Case, Item);
}

void UTacInventoryPage::ToggleEquip()
{
	UTacLockerSubsystem* Locker = GetLocker();
	if (!Locker || !Selected || !Selected->Weapon)
	{
		return;
	}
	if (Locker->GetLocker().GetEquipped(*Selected->Weapon) == Selected->GetFName())
	{
		Locker->Unequip(*Selected->Weapon);
	}
	else
	{
		Locker->Equip(*Selected);
	}
	PlayClick();
}

void UTacInventoryPage::ScrapSelected()
{
	UTacLockerSubsystem* Locker = GetLocker();
	if (!Locker || !Selected || !GetWorld())
	{
		return;
	}
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= ScrapArmedUntil)
	{
		ScrapArmedUntil = Now + ScrapConfirmTime;
		RefreshDetails();
		return;
	}
	ScrapArmedUntil = 0.0;
	// The newest copy goes first: the oldest one keeps its history.
	const FTacOwnedSkin* Newest = nullptr;
	for (const FTacOwnedSkin& Item : Locker->GetLocker().GetData().Items)
	{
		if (Item.Skin == Selected->GetFName() && (!Newest || Item.AcquiredUtc >= Newest->AcquiredUtc))
		{
			Newest = &Item;
		}
	}
	if (Newest)
	{
		Locker->Scrap(Newest->Id);
		UGameplayStatics::PlaySound2D(this, Cosmetics().CoinSound);
	}
}

#undef LOCTEXT_NAMESPACE
