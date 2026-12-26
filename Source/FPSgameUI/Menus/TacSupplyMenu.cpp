#include "Menus/TacSupplyMenu.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Economy/TacEconomy.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacUserSettings.h"
#include "Widgets/TacGauge.h"
#include "Widgets/TacPainter.h"

#define LOCTEXT_NAMESPACE "TacSupply"

namespace
{
	constexpr double SupplyRefreshInterval = 0.15;

	//~ Dial geometry, in local units of a 720 x 720 widget.
	constexpr float DialSize = 720.f;
	constexpr float HubRadius = 88.f;
	constexpr float CategoryInner = 98.f;
	constexpr float CategoryOuter = 196.f;
	constexpr float ArticleInner = 208.f;
	constexpr float ArticleOuter = 346.f;
	constexpr float CategorySweep = 60.f;
	constexpr float ArticleSweep = 46.f;
	constexpr float Gap = 1.4f;

	int32 DigitOf(const FKey& Key)
	{
		const FKey Digits[] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Digits); ++Index)
		{
			if (Key == Digits[Index])
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/** Already carried or worn. Armour counts while it is undamaged. */
	bool IsOwned(const ATacPlayerState* Self, const UTacItemDefinition& Item)
	{
		const ATacCharacter* Character = Self ? Self->GetTacCharacter() : nullptr;
		if (!Character)
		{
			return false;
		}
		if (const UTacGearDefinition* Gear = Cast<UTacGearDefinition>(&Item))
		{
			const UTacHealthComponent* Vitals = Character->GetHealth();
			switch (Gear->GearType)
			{
			case ETacGearType::PurgeKit:		return Character->GetInventory()->HasPurgeKit();
			case ETacGearType::VestAndHelmet:	return Vitals->GetArmor() >= UTacHealthComponent::MaxArmor && Vitals->HasHelmet();
			default:							return Vitals->GetArmor() >= UTacHealthComponent::MaxArmor;
			}
		}
		return Character->GetInventory()->FindByDefinition(&Item) != nullptr;
	}

	float Normalize(float Degrees)
	{
		const float Wrapped = FMath::Fmod(Degrees, 360.f);
		return Wrapped < 0.f ? Wrapped + 360.f : Wrapped;
	}

	bool InSpan(float Angle, float Start, float Sweep)
	{
		return Normalize(Angle - Start) < Sweep;
	}

	FVector2f Along(float Degrees)
	{
		const float Radians = FMath::DegreesToRadians(Degrees);
		return FVector2f(FMath::Cos(Radians), FMath::Sin(Radians));
	}

	FVector2f IconSize(const UTexture2D* Icon, float Height)
	{
		const FIntPoint Pixels = Icon ? Icon->GetImportedSize() : FIntPoint(8, 3);
		return FVector2f(Height * FMath::Max(1, Pixels.X) / FMath::Max(1, Pixels.Y), Height);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Dial
// ---------------------------------------------------------------------------------------------------------------------

const TArray<UTacSupplyDial::FCategory>& UTacSupplyDial::GetCategories()
{
	// Six directions, the order of the number keys. Close quarters joins the two short-range families.
	static const TArray<FCategory> Categories = {
		{ LOCTEXT("Sidearms", "SIDEARMS"), { ETacItemCategory::Sidearm } },
		{ LOCTEXT("Close", "CLOSE QUARTERS"), { ETacItemCategory::SMG, ETacItemCategory::Shotgun } },
		{ LOCTEXT("Rifles", "RIFLES"), { ETacItemCategory::Rifle } },
		{ LOCTEXT("Precision", "PRECISION"), { ETacItemCategory::Precision } },
		{ LOCTEXT("Utility", "UTILITY"), { ETacItemCategory::Utility } },
		{ LOCTEXT("Gear", "GEAR"), { ETacItemCategory::Armor, ETacItemCategory::Equipment } } };
	return Categories;
}

UWidget* UTacSupplyDial::Build()
{
	SetVisibility(ESlateVisibility::Visible);
	return MakeSized(MakeSpace(1.f, 1.f), DialSize, DialSize);
}

float UTacSupplyDial::GetCategoryStart(int32 Index) const
{
	// The first category sits at the top, the rest follow clockwise.
	return -90.f - CategorySweep * 0.5f + Index * CategorySweep;
}

void UTacSupplyDial::GetArticleSpan(int32 Index, float& OutStart, float& OutSweep) const
{
	OutSweep = FMath::Min(ArticleSweep, 330.f / FMath::Max(1, Articles.Num()));
	const float Centre = GetCategoryStart(Category) + CategorySweep * 0.5f;
	OutStart = Centre - OutSweep * Articles.Num() * 0.5f + OutSweep * Index;
}

void UTacSupplyDial::SelectCategory(int32 Index)
{
	const int32 Clamped = FMath::Clamp(Index, 0, GetCategories().Num() - 1);
	if (Clamped == Category && Articles.Num() > 0)
	{
		return;
	}
	Category = Clamped;
	Fan = 0.f;
	HotArticle = INDEX_NONE;
	Articles.Reset();
	RefreshArticles(GetMatchPlayer());
	PlayHover();
	if (OnHover)
	{
		OnHover(Articles.Num() > 0 ? Articles[0].Item.Get() : nullptr);
	}
}

void UTacSupplyDial::RefreshArticles(const ATacPlayerState* Self)
{
	const ETacSide Side = Self ? Self->GetSide() : ETacSide::None;
	const TArray<ETacItemCategory>& Kinds = GetCategories()[Category].Kinds;
	TArray<const UTacItemDefinition*> Items;
	for (const UTacItemDefinition* Item : UTacContent::Get().GetCatalog().Items)
	{
		if (Item && Item->Price > 0 && Kinds.Contains(Item->Category) && (Side == ETacSide::None || Item->IsAllowedForSide(Side)))
		{
			Items.Add(Item);
		}
	}
	Items.StableSort([](const UTacItemDefinition& A, const UTacItemDefinition& B) { return A.Price < B.Price; });

	Articles.SetNum(Items.Num());
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		FTacDialArticle& Article = Articles[Index];
		Article.Item = Items[Index];
		Article.Result = UTacEconomyComponent::CheckPurchase(Self, Items[Index]);
		Article.bOwned = IsOwned(Self, *Items[Index]);
	}
}

void UTacSupplyDial::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	Fan = FMath::Min(1.f, Fan + InDeltaTime / 0.16f);
}

void UTacSupplyDial::UpdateHover(const FGeometry& Geometry, const FVector2D& ScreenPosition)
{
	const FVector2D Local = Geometry.AbsoluteToLocal(ScreenPosition) - Geometry.GetLocalSize() * 0.5;
	const float Radius = static_cast<float>(Local.Size());
	const float Angle = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(Local.Y), static_cast<float>(Local.X)));

	int32 NewCategory = INDEX_NONE;
	int32 NewArticle = INDEX_NONE;
	if (Radius >= CategoryInner && Radius <= CategoryOuter)
	{
		for (int32 Index = 0; Index < GetCategories().Num(); ++Index)
		{
			if (InSpan(Angle, GetCategoryStart(Index), CategorySweep))
			{
				NewCategory = Index;
			}
		}
	}
	else if (Radius >= ArticleInner - 4.f && Radius <= ArticleOuter + 10.f)
	{
		for (int32 Index = 0; Index < Articles.Num(); ++Index)
		{
			float Start, Sweep;
			GetArticleSpan(Index, Start, Sweep);
			if (InSpan(Angle, Start, Sweep))
			{
				NewArticle = Index;
			}
		}
	}

	HotCategory = NewCategory;
	// Sweeping over a category opens it; the articles are outside, in the same direction.
	if (NewCategory != INDEX_NONE && NewCategory != Category)
	{
		SelectCategory(NewCategory);
	}
	if (NewArticle != HotArticle)
	{
		HotArticle = NewArticle;
		if (HotArticle != INDEX_NONE)
		{
			PlayHover();
			if (OnHover)
			{
				OnHover(Articles[HotArticle].Item.Get());
			}
		}
	}
}

FReply UTacSupplyDial::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UpdateHover(InGeometry, InMouseEvent.GetScreenSpacePosition());
	return FReply::Handled();
}

FReply UTacSupplyDial::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UpdateHover(InGeometry, InMouseEvent.GetScreenSpacePosition());
	PressedArticle = HotArticle;
	return FReply::Handled();
}

FReply UTacSupplyDial::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UpdateHover(InGeometry, InMouseEvent.GetScreenSpacePosition());
	if (HotArticle != INDEX_NONE && HotArticle == PressedArticle && Articles.IsValidIndex(HotArticle))
	{
		const UTacItemDefinition* Item = Articles[HotArticle].Item.Get();
		if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
		{
			if (OnReturn)
			{
				OnReturn(Item);
			}
		}
		else if (OnBuy)
		{
			OnBuy(Item);
		}
	}
	PressedArticle = INDEX_NONE;
	return FReply::Handled();
}

void UTacSupplyDial::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	HotCategory = INDEX_NONE;
	HotArticle = INDEX_NONE;
}

int32 UTacSupplyDial::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Centre = FVector2f(AllottedGeometry.GetLocalSize()) * 0.5f;
	const FSlateFontInfo Number = TacStyle::GetFont(ETacFont::Strong, 10.f);
	const FSlateFontInfo Label = TacStyle::GetFont(ETacFont::Label, 9.5f);
	const FSlateFontInfo Name = TacStyle::GetFont(ETacFont::Strong, 12.f);
	const FSlateFontInfo Price = TacStyle::GetFont(ETacFont::Display, 14.f);
	const FSlateFontInfo Big = TacStyle::GetFont(ETacFont::Display, 30.f);

	// Rings.
	for (int32 Index = 0; Index < GetCategories().Num(); ++Index)
	{
		const bool bSelected = Index == Category;
		const FLinearColor Fill = bSelected ? TacStyle::PlateHover : (Index == HotCategory ? TacStyle::PlateHover : TacStyle::WithAlpha(TacStyle::PlateRaised, 0.94f));
		Painter.Sector(Centre, CategoryInner, CategoryOuter, GetCategoryStart(Index) + Gap, CategorySweep - Gap * 2.f, Fill);
	}
	const float Shift = (1.f - Fan) * -18.f;
	for (int32 Index = 0; Index < Articles.Num(); ++Index)
	{
		float Start, Sweep;
		GetArticleSpan(Index, Start, Sweep);
		const FTacDialArticle& Article = Articles[Index];
		const bool bAvailable = Article.Result == ETacPurchaseResult::Success || Article.bOwned;
		const FLinearColor Fill = Index == HotArticle ? TacStyle::PlateHover : TacStyle::WithAlpha(TacStyle::PlateRaised, bAvailable ? 0.94f : 0.6f);
		Painter.Sector(Centre, ArticleInner + Shift, ArticleOuter + Shift, Start + Gap, Sweep - Gap * 2.f, TacStyle::WithAlpha(Fill, Fill.A * Fan));
	}
	Painter.Sector(Centre, 0.f, HubRadius, 0.f, 360.f, TacStyle::PlateSolid);
	Painter.Raise();

	// Edges: the open category and the article under the cursor carry the accent; owned articles a green rim.
	Painter.Sector(Centre, CategoryOuter - 4.f, CategoryOuter, GetCategoryStart(Category) + Gap, CategorySweep - Gap * 2.f, TacStyle::Accent);
	for (int32 Index = 0; Index < Articles.Num(); ++Index)
	{
		float Start, Sweep;
		GetArticleSpan(Index, Start, Sweep);
		const FTacDialArticle& Article = Articles[Index];
		if (Index == HotArticle || Article.bOwned)
		{
			const FLinearColor Rim = Article.bOwned ? TacStyle::Good : (Article.Result == ETacPurchaseResult::Success ? TacStyle::Accent : TacStyle::Danger);
			Painter.Sector(Centre, ArticleOuter + Shift - 4.f, ArticleOuter + Shift, Start + Gap, Sweep - Gap * 2.f, TacStyle::WithAlpha(Rim, Fan));
		}
	}
	Painter.Arc(Centre, HubRadius, 0.f, 360.f, TacStyle::Rule, 1.f);
	for (int32 Index = 0; Index < Articles.Num(); ++Index)
	{
		// A hairline along the outside keeps every article readable against a dark wall.
		float Start, Sweep;
		GetArticleSpan(Index, Start, Sweep);
		Painter.Arc(Centre, ArticleOuter + Shift, Start + Gap, Sweep - Gap * 2.f, TacStyle::WithAlpha(TacStyle::Rule, Fan), 1.f);
	}
	Painter.Raise();

	// Category contents: key, a typical silhouette, name.
	const UTacItemCatalog& Catalog = UTacContent::Get().GetCatalog();
	for (int32 Index = 0; Index < GetCategories().Num(); ++Index)
	{
		const FCategory& Entry = GetCategories()[Index];
		const FVector2f Direction = Along(GetCategoryStart(Index) + CategorySweep * 0.5f);
		const bool bSelected = Index == Category;
		const FLinearColor Ink = bSelected ? TacStyle::Text : TacStyle::TextDim;
		const FVector2f Middle = Centre + Direction * 150.f;
		Painter.Text(FText::AsNumber(Index + 1), Middle + FVector2f(0.f, -32.f), Number, bSelected ? TacStyle::Accent : TacStyle::TextFaint, FVector2f(0.5f, 0.5f));
		const UTexture2D* Sample = nullptr;
		for (const UTacItemDefinition* Item : Catalog.Items)
		{
			if (Item && Item->Price > 0 && Item->Icon && Entry.Kinds.Contains(Item->Category))
			{
				Sample = Item->Icon;
			}
		}
		Painter.Picture(Sample, Middle + FVector2f(0.f, -10.f), IconSize(Sample, 22.f), TacStyle::WithAlpha(Ink, 0.9f));
		Painter.Text(Entry.Name, Middle + FVector2f(0.f, 15.f), Label, Ink, FVector2f(0.5f, 0.5f));
	}

	// Article contents: key, silhouette, name, price or state.
	for (int32 Index = 0; Index < Articles.Num(); ++Index)
	{
		const FTacDialArticle& Article = Articles[Index];
		const UTacItemDefinition* Item = Article.Item.Get();
		if (!Item)
		{
			continue;
		}
		float Start, Sweep;
		GetArticleSpan(Index, Start, Sweep);
		const FVector2f Direction = Along(Start + Sweep * 0.5f);
		const bool bAvailable = Article.Result == ETacPurchaseResult::Success;
		const FLinearColor Ink = TacStyle::WithAlpha(bAvailable || Article.bOwned ? TacStyle::Text : TacStyle::TextFaint, Fan);
		const FVector2f Middle = Centre + Direction * (277.f + Shift);
		Painter.Text(FText::AsNumber(Index + 1), Middle + FVector2f(0.f, -44.f), Number, TacStyle::WithAlpha(TacStyle::TextFaint, Fan), FVector2f(0.5f, 0.5f));
		const float Height = Item->Slot == ETacEquipSlot::Utility || Item->Slot == ETacEquipSlot::None ? 30.f : 26.f;
		Painter.Picture(Item->Icon, Middle + FVector2f(0.f, -20.f), IconSize(Item->Icon, Height), Ink);
		Painter.Text(Item->DisplayName, Middle + FVector2f(0.f, 9.f), Name, Ink, FVector2f(0.5f, 0.5f));
		const FText State = Article.bOwned ? LOCTEXT("Owned", "OWNED") : TacStyle::FormatFunds(Item->Price);
		const FLinearColor StateColor = Article.bOwned ? TacStyle::Good : (bAvailable ? TacStyle::Good : TacStyle::Danger);
		Painter.Text(State, Middle + FVector2f(0.f, 28.f), Price, TacStyle::WithAlpha(StateColor, Fan), FVector2f(0.5f, 0.5f));
	}

	// Hub: funds, or the article under the cursor.
	if (Articles.IsValidIndex(HotArticle) && Articles[HotArticle].Item.IsValid())
	{
		const UTacItemDefinition* Item = Articles[HotArticle].Item.Get();
		Painter.Text(TacStyle::FormatFunds(Item->Price), Centre + FVector2f(0.f, -8.f), Big, Articles[HotArticle].Result == ETacPurchaseResult::Success ? TacStyle::Good : TacStyle::Danger, FVector2f(0.5f, 0.5f));
		Painter.Text(Item->DisplayName, Centre + FVector2f(0.f, 24.f), Label, TacStyle::TextDim, FVector2f(0.5f, 0.5f));
	}
	else
	{
		Painter.Text(Funds, Centre + FVector2f(0.f, -8.f), Big, TacStyle::Good, FVector2f(0.5f, 0.5f));
		Painter.Text(FundsNote, Centre + FVector2f(0.f, 24.f), Label, TacStyle::TextDim, FVector2f(0.5f, 0.5f));
	}
	return Painter.GetLayer();
}

// ---------------------------------------------------------------------------------------------------------------------
// Screen
// ---------------------------------------------------------------------------------------------------------------------

void UTacSupplyMenu::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
}

UWidget* UTacSupplyMenu::Build()
{
	Dial = Make<UTacSupplyDial>();
	Dial->OnBuy = [this](const UTacItemDefinition* Item) { Buy(Item); };
	Dial->OnReturn = [this](const UTacItemDefinition* Item)
	{
		if (ATacPlayerController* Controller = GetMatchController())
		{
			Controller->RequestRefund(Item);
		}
	};
	Dial->OnHover = [this](const UTacItemDefinition* Item) { ShowDetails(Item); };

	// Left: what this is, saved loadouts, the crew.
	Clock = MakeParagraph(FText::GetEmpty(), 12.f, 380.f);
	UVerticalBox* Presets = Make<UVerticalBox>();
	for (int32 Index = 0; Index < UTacUserSettings::NumPresets; ++Index)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetFontSize(13.f);
		Button->OnPressed = [this, Index]()
		{
			if (ATacPlayerController* Controller = GetMatchController())
			{
				Controller->RequestPreset(Index);
			}
		};
		PresetButtons.Add(Button);
		Add(Presets, Button, FMargin(0.f, 0.f, 0.f, 4.f));
	}
	Crew = Make<UVerticalBox>();
	Message = MakeText(FText::GetEmpty(), ETacFont::Strong, 12.f, TacStyle::Amber);
	Message->SetAutoWrapText(true);

	UVerticalBox* Left = Make<UVerticalBox>();
	Add(Left, MakeText(LOCTEXT("Title", "SUPPLY"), ETacFont::Display, 34.f));
	Add(Left, Clock, FMargin(0.f, 2.f, 0.f, 0.f));
	Add(Left, MakeRule(1.f, 1.f), FMargin(0.f, 14.f, 0.f, 14.f));
	Add(Left, MakeText(LOCTEXT("Presets", "SAVED LOADOUTS"), ETacFont::Label, 8.5f, TacStyle::TextDim), FMargin(0.f, 0.f, 0.f, 6.f));
	Add(Left, Presets);
	Add(Left, MakeText(LOCTEXT("Crew", "CREW"), ETacFont::Label, 8.5f, TacStyle::TextDim), FMargin(0.f, 16.f, 0.f, 6.f));
	Add(Left, Crew);
	Add(Left, Message, FMargin(0.f, 12.f, 0.f, 0.f));

	// Right: facts about the article under the cursor.
	DetailIcon = MakeItemIcon(80.f);
	DetailName = MakeText(FText::GetEmpty(), ETacFont::Display, 26.f);
	DetailStatus = MakeText(FText::GetEmpty(), ETacFont::Strong, 12.f, TacStyle::Amber);
	DetailText = MakeParagraph(FText::GetEmpty(), 12.f, 344.f);
	DetailStats = Make<UVerticalBox>();
	UOverlay* Picture = Make<UOverlay>();
	Add(Picture, MakeHatch(TacStyle::WithAlpha(TacStyle::Rule, 0.18f)));
	Add(Picture, DetailIcon, HAlign_Center, VAlign_Center);
	UVerticalBox* Right = Make<UVerticalBox>();
	Add(Right, MakeSized(Picture, 0.f, 116.f), FMargin(0.f, 0.f, 0.f, 12.f));
	Add(Right, DetailName);
	Add(Right, DetailStatus);
	Add(Right, DetailText, FMargin(0.f, 6.f, 0.f, 14.f));
	Add(Right, DetailStats);

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Stretch(Canvas, MakeRule(1.f, 1.f, TacStyle::Scrim));
	Place(Canvas, Dial, FVector2D(0.5), FVector2D(0.5), FVector2D(0.0, 10.0));
	Place(Canvas, MakeSized(MakePlate(Left, TacStyle::WithAlpha(TacStyle::PlateSolid, 0.9f), FMargin(22.f, 18.f)), 420.f, 0.f), FVector2D(0.0, 0.5), FVector2D(0.0, 0.5), FVector2D(64.0, 0.0));
	Place(Canvas, MakeSized(MakePlate(Right, TacStyle::WithAlpha(TacStyle::PlateSolid, 0.9f), FMargin(22.f, 18.f)), 390.f, 0.f), FVector2D(1.0, 0.5), FVector2D(1.0, 0.5), FVector2D(-64.0, 0.0));
	return Canvas;
}

void UTacSupplyMenu::Open()
{
	bArticleKeys = false;
	MessageUntil = 0.0;
	ShownCrew.Reset();
	Crew->ClearChildren();
	// The last used category stays open: most players buy the same kind of thing every round.
	Dial->SelectCategory(Dial->GetCategory());
	Refresh();
	ShowDetails(Dial->GetArticles().Num() > 0 ? Dial->GetArticles()[0].Item.Get() : nullptr);
	SetKeyboardFocus();
}

void UTacSupplyMenu::Buy(const UTacItemDefinition* Item)
{
	if (ATacPlayerController* Controller = GetMatchController())
	{
		Controller->RequestPurchase(Item);
	}
}

void UTacSupplyMenu::ShowResult(const UTacItemDefinition* Item, ETacPurchaseResult Result)
{
	if (!IsVisible())
	{
		return;
	}
	const bool bBought = Result == ETacPurchaseResult::Success;
	if (bBought)
	{
		PlayPurchase();
	}
	else
	{
		PlayDenied();
	}
	const FText Description = UTacEconomyComponent::DescribeResult(Result);
	Message->SetText(Item ? FText::Format(LOCTEXT("Result", "{0}: {1}"), Item->DisplayName, Description) : Description);
	Message->SetColorAndOpacity(FSlateColor(bBought ? TacStyle::Good : TacStyle::Amber));
	MessageUntil = GetWorld()->GetRealTimeSeconds() + 3.0;
	NextRefresh = 0.0;
}

FReply UTacSupplyMenu::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (const int32 Digit = DigitOf(Key); Digit != INDEX_NONE)
	{
		if (InKeyEvent.IsRepeat())
		{
			return FReply::Handled();
		}
		if (!bArticleKeys)
		{
			if (Digit < UTacSupplyDial::GetCategories().Num())
			{
				Dial->SelectCategory(Digit);
				PlayClick();
				bArticleKeys = true;
			}
		}
		else if (Dial->GetArticles().IsValidIndex(Digit))
		{
			Buy(Dial->GetArticles()[Digit].Item.Get());
			bArticleKeys = false;
		}
		return FReply::Handled();
	}
	if (Key == EKeys::BackSpace && bArticleKeys)
	{
		bArticleKeys = false;
		return FReply::Handled();
	}
	// Everything else, movement in particular, falls through to the game.
	return FReply::Unhandled();
}

// ---------------------------------------------------------------------------------------------------------------------
// Details
// ---------------------------------------------------------------------------------------------------------------------

void UTacSupplyMenu::AddStat(const FText& Label, float Fraction, const FText& Value)
{
	UTacGauge* Gauge = Make<UTacGauge>();
	Gauge->Setup(150.f, 5.f, 10);
	Gauge->SetFraction(Fraction);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeText(Label, ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(), VAlign_Center, 1.f);
	Add(Row, Gauge);
	Add(Row, MakeSized(MakeText(Value, ETacFont::Strong, 11.f, TacStyle::Text, ETextJustify::Right), 62.f, 0.f));
	Add(DetailStats, Row, FMargin(0.f, 0.f, 0.f, 7.f));
}

void UTacSupplyMenu::AddFirearmStats(const UTacFirearmDefinition& Firearm)
{
	FNumberFormattingOptions OneDigit;
	OneDigit.SetMaximumFractionalDigits(1);
	const FTacDamageProfile& Damage = Firearm.Damage;
	AddStat(LOCTEXT("Damage", "Damage"), Damage.BaseDamage * Damage.PelletCount / 130.f,
		Damage.PelletCount > 1 ? FText::Format(LOCTEXT("Pellets", "{0} x {1}"), Damage.PelletCount, FText::AsNumber(Damage.BaseDamage)) : FText::AsNumber(Damage.BaseDamage));
	AddStat(LOCTEXT("Rate", "Rate of fire"), Firearm.Fire.RoundsPerMinute / 900.f, FText::AsNumber(FMath::RoundToInt(Firearm.Fire.RoundsPerMinute)));

	// Accuracy: how far a steady shot strays at 30 m. Control: how far the first ten rounds of a spray climb.
	const float Stray = 3000.f * FMath::Tan(FMath::DegreesToRadians(Firearm.Accuracy.StandingSpread + Firearm.Accuracy.PelletSpread));
	AddStat(LOCTEXT("Accuracy", "Accuracy"), 1.f - FMath::Clamp(Stray / 60.f, 0.f, 0.95f), FText::Format(LOCTEXT("Centimetres", "{0} cm"), FMath::RoundToInt(Stray)));
	float Climb = 0.f;
	for (int32 Index = 0; Index < FMath::Min(10, Firearm.Recoil.Pattern.Num()); ++Index)
	{
		Climb = FMath::Max(Climb, static_cast<float>(Firearm.Recoil.Pattern[Index].Size()));
	}
	AddStat(LOCTEXT("Control", "Control"), 1.f - FMath::Clamp(Climb / 8.f, 0.f, 0.95f), FText::Format(LOCTEXT("Degrees", "{0} deg"), FText::AsNumber(Climb, &OneDigit)));
	AddStat(LOCTEXT("Piercing", "Armor piercing"), Damage.ArmorPenetration, FText::AsPercent(Damage.ArmorPenetration));
	AddStat(LOCTEXT("Mobility", "Mobility"), (Firearm.MoveSpeedScale - 0.65f) / 0.35f, FText::AsPercent(Firearm.MoveSpeedScale));

	const float Reload = Firearm.Ammo.bShellByShell ? Firearm.Ammo.ShellInsertTime * Firearm.Ammo.MagazineSize : Firearm.Ammo.ReloadTime;
	const FText Magazine = FText::Format(LOCTEXT("Magazine", "{0} rounds, {1} in reserve, {2} s reload"), Firearm.Ammo.MagazineSize, Firearm.Ammo.ReserveAmmo, FText::AsNumber(Reload, &OneDigit));
	Add(DetailStats, MakeText(Magazine, ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(0.f, 6.f, 0.f, 0.f));
	const FText Reward = FText::Format(LOCTEXT("Reward", "{0} per elimination"), TacStyle::FormatFunds(Firearm.EliminationReward));
	Add(DetailStats, MakeText(Reward, ETacFont::Body, 11.f, TacStyle::Good), FMargin(0.f, 3.f, 0.f, 0.f));
}

void UTacSupplyMenu::ShowDetails(const UTacItemDefinition* Item)
{
	Detailed = Item;
	DetailStats->ClearChildren();
	SetItemIcon(*DetailIcon, Item, 80.f);
	DetailName->SetText(Item ? Item->DisplayName : FText::GetEmpty());
	DetailText->SetText(Item ? Item->Description : FText::GetEmpty());
	if (const UTacFirearmDefinition* Firearm = Cast<UTacFirearmDefinition>(Item))
	{
		AddFirearmStats(*Firearm);
	}
	else if (const UTacThrowableDefinition* Throwable = Cast<UTacThrowableDefinition>(Item))
	{
		AddStat(LOCTEXT("Radius", "Radius"), Throwable->EffectRadius / 900.f, FText::Format(LOCTEXT("RadiusValue", "{0} m"), FText::AsNumber(FMath::RoundToFloat(Throwable->EffectRadius / 10.f) / 10.f)));
		if (Throwable->EffectDuration > 0.f)
		{
			AddStat(LOCTEXT("Duration", "Duration"), Throwable->EffectDuration / 18.f, FText::Format(LOCTEXT("Seconds", "{0} s"), FText::AsNumber(Throwable->EffectDuration)));
		}
		Add(DetailStats, MakeText(FText::Format(LOCTEXT("Carry", "Carry up to {0}"), Throwable->MaxCarried), ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(0.f, 4.f, 0.f, 0.f));
	}
	Refresh();
}

// ---------------------------------------------------------------------------------------------------------------------
// Updates
// ---------------------------------------------------------------------------------------------------------------------

void UTacSupplyMenu::RefreshPresets()
{
	const TArray<FTacBuyPreset>& Presets = UTacUserSettings::Get().BuyPresets;
	for (int32 Index = 0; Index < PresetButtons.Num() && Index < Presets.Num(); ++Index)
	{
		int32 Total = 0;
		for (const FName& ItemName : Presets[Index].Items)
		{
			const UTacItemDefinition* Item = UTacContent::Get().GetCatalog().FindByName(ItemName);
			Total += Item ? Item->Price : 0;
		}
		PresetButtons[Index]->SetLabel(FText::FromString(Presets[Index].Name.ToUpper()));
		PresetButtons[Index]->SetNote(TacStyle::FormatFunds(Total));
	}
}

void UTacSupplyMenu::RefreshCrew()
{
	const ATacPlayerController* Controller = GetMatchController();
	if (!Controller || Controller->GetTeamView()->GetTeammates() == ShownCrew)
	{
		return;
	}
	ShownCrew = Controller->GetTeamView()->GetTeammates();
	Crew->ClearChildren();
	for (const FTacTeammateInfo& Info : ShownCrew)
	{
		if (!Info.Player || Info.Player == GetMatchPlayer())
		{
			continue;
		}
		UImage* Weapon = MakeItemIcon(16.f, TacStyle::TextDim);
		SetItemIcon(*Weapon, UTacContent::Get().GetCatalog().GetItem(Info.WeaponIndex), 16.f);
		UTextBlock* Name = MakeText(FText::FromString(Info.Player->GetPlayerName()), ETacFont::Strong, 11.f);
		Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		UHorizontalBox* Row = Make<UHorizontalBox>();
		Add(Row, Name, FMargin(), VAlign_Center, 1.f);
		Add(Row, Weapon, FMargin(8.f, 0.f));
		Add(Row, MakeGlyph(Info.Armor > 0 ? ETacGlyph::Vest : ETacGlyph::None, 13.f, TacStyle::TextDim));
		Add(Row, MakeGlyph(Info.bHelmet ? ETacGlyph::Helmet : ETacGlyph::None, 13.f, TacStyle::TextDim), FMargin(3.f, 0.f));
		Add(Row, MakeGlyph(Info.bPurgeKit ? ETacGlyph::PurgeKit : ETacGlyph::None, 13.f, TacStyle::Good));
		Add(Row, MakeSized(MakeText(TacStyle::FormatFunds(Info.Funds), ETacFont::Display, 11.f, TacStyle::Good, ETextJustify::Right), 76.f, 0.f));
		Add(Crew, MakePlate(Row, TacStyle::PlateRaised, FMargin(10.f, 4.f)), FMargin(0.f, 0.f, 0.f, 3.f));
	}
}

void UTacSupplyMenu::Refresh()
{
	const ATacPlayerState* Self = GetMatchPlayer();
	const ATacGameState* Match = GetMatchState();
	if (!Self || !Match)
	{
		return;
	}
	const bool bFree = Match->IsPractice() || Match->GetPhase() == ETacMatchPhase::Warmup;
	Dial->SetFunds(bFree ? LOCTEXT("Free", "FREE") : TacStyle::FormatFunds(Self->GetFunds()),
		bFree ? LOCTEXT("FreeNote", "NO CHARGE") : FText::Format(LOCTEXT("Closes", "CLOSES IN {0} S"), FMath::CeilToInt(Match->GetBuyTimeRemaining())));
	Clock->SetText(bFree ? LOCTEXT("FreeHint", "Everything is free of charge for now. Sweep over a category to open it, click an article to buy. Two number keys work too: category, then article.")
		: LOCTEXT("Hint", "Sweep over a category to open it, click an article to buy, right click to return it during staging. Two number keys work too: category, then article."));
	Dial->RefreshArticles(Self);

	// What would happen when buying the detailed article right now.
	const FTacDialArticle* Article = Dial->GetArticles().FindByPredicate([this](const FTacDialArticle& Entry) { return Entry.Item.Get() == Detailed; });
	FText Status;
	if (Article && Article->bOwned)
	{
		Status = LOCTEXT("OwnedStatus", "Carried. Right click returns it during staging.");
	}
	else if (Article && Article->Result != ETacPurchaseResult::Success)
	{
		Status = UTacEconomyComponent::DescribeResult(Article->Result);
	}
	DetailStatus->SetText(Status);
	DetailStatus->SetColorAndOpacity(FSlateColor(Article && Article->bOwned ? TacStyle::Good : TacStyle::Amber));
	SetShown(*DetailStatus, !Status.IsEmpty());

	RefreshPresets();
	RefreshCrew();
	SetShown(*Message, GetWorld()->GetRealTimeSeconds() < MessageUntil);
}

void UTacSupplyMenu::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= NextRefresh)
	{
		NextRefresh = Now + SupplyRefreshInterval;
		Refresh();
	}
}

#undef LOCTEXT_NAMESPACE
