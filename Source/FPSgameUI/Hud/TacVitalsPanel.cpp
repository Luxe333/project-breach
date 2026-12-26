#include "Hud/TacVitalsPanel.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Economy/TacEconomy.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacTeamView.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacVitals"

UWidget* UTacVitalsPanel::Build()
{
	// Funds, only while they matter.
	Funds = MakeText(FText::GetEmpty(), ETacFont::Display, 22.f, TacStyle::Good);
	SupplyHint = MakeText(FText::GetEmpty(), ETacFont::Body, 11.f, TacStyle::TextDim);
	UHorizontalBox* Money = Make<UHorizontalBox>();
	Add(Money, Funds);
	Add(Money, SupplyHint, FMargin(12.f, 3.f, 0.f, 0.f));
	FundsRow = MakePlate(Money, TacStyle::Plate, FMargin(14.f, 5.f));

	Health = MakeText(FText::GetEmpty(), ETacFont::Display, 40.f);
	HealthBar = Make<UTacGauge>();
	HealthBar->Setup(196.f, 9.f, 10, true);

	Armor = MakeText(FText::GetEmpty(), ETacFont::Display, 15.f, TacStyle::TextDim);
	ArmorBar = Make<UTacGauge>();
	ArmorBar->Setup(196.f, 4.f, 10);
	ArmorBar->SetColor(TacStyle::TextDim);
	Vest = MakeGlyph(ETacGlyph::Vest, 17.f, TacStyle::TextDim);
	Helmet = MakeGlyph(ETacGlyph::Helmet, 17.f, TacStyle::TextDim);
	Kit = MakeGlyph(ETacGlyph::PurgeKit, 17.f, TacStyle::Good);

	UHorizontalBox* Gear = Make<UHorizontalBox>();
	Add(Gear, Vest);
	Add(Gear, Armor, FMargin(6.f, 0.f, 12.f, 0.f));
	Add(Gear, Helmet, FMargin(0.f, 0.f, 10.f, 0.f));
	Add(Gear, Kit);

	UVerticalBox* Bars = Make<UVerticalBox>();
	Add(Bars, HealthBar);
	Add(Bars, ArmorBar, FMargin(0.f, 4.f, 0.f, 6.f));
	Add(Bars, MakeSized(Gear, 0.f, 20.f));

	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeSized(Health, 88.f, 0.f));
	Add(Row, Bars, FMargin(6.f, 2.f, 0.f, 0.f));
	Main = MakePlate(Row, TacStyle::Plate, FMargin(14.f, 6.f, 16.f, 6.f));

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, FundsRow, FMargin(0.f, 0.f, 0.f, 6.f), HAlign_Left);
	Add(Column, Main, FMargin(), HAlign_Left);
	return Column;
}

void UTacVitalsPanel::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	const ATacCharacter* Viewed = Context.Viewed;
	const bool bShow = Viewed && Viewed->IsAlive();
	SetShown(*Main, bShow);

	// Funds belong to the player, not to whoever they are watching.
	const bool bBuying = Context.Match && Context.Self && Context.bAlive && Context.Match->IsBuyPeriod();
	SetShown(*FundsRow, bBuying);
	if (bBuying)
	{
		if (ShownFunds.Update(Context.Self->GetFunds()))
		{
			Funds->SetText(TacStyle::FormatFunds(Context.Self->GetFunds()));
		}
		const ATacCharacter* Own = Context.Self->GetTacCharacter();
		const bool bFree = Context.Match->IsPractice() || Context.Match->GetPhase() == ETacMatchPhase::Warmup;
		const bool bInZone = bFree || (Own && ATacBuyZone::IsInZoneOf(GetWorld(), Own->GetActorLocation(), Own->GetSide()));
		const int32 Seconds = bFree ? 0 : FMath::CeilToInt(Context.Match->GetBuyTimeRemaining());
		if (ShownHint.Update(Seconds * 4 + (bInZone ? 1 : 0) + (bFree ? 2 : 0)))
		{
			const FText Key = TacStyle::GetKeyName(TEXT("BuyMenu"));
			SupplyHint->SetText(bFree ? FText::Format(LOCTEXT("SupplyFree", "[{0}] Supply, free of charge"), Key)
				: (bInZone ? FText::Format(LOCTEXT("Supply", "[{0}] Supply, closes in {1} s"), Key, Seconds) : LOCTEXT("SupplyAway", "Return to staging to buy")));
		}
	}
	if (!bShow)
	{
		return;
	}

	// Exact values exist on the owner; for a spectated team-mate they come through the team view.
	const UTacHealthComponent* Vitals = Viewed->GetHealth();
	const bool bRemote = Context.bSpectating && Context.ViewedInfo;
	const int32 HealthValue = bRemote ? Context.ViewedInfo->Health : FMath::CeilToInt(Vitals->GetHealth());
	const int32 ArmorValue = bRemote ? Context.ViewedInfo->Armor : FMath::CeilToInt(Vitals->GetArmor());
	const bool bHelmet = bRemote ? Context.ViewedInfo->bHelmet : Vitals->HasHelmet();
	const bool bKit = bRemote ? Context.ViewedInfo->bPurgeKit : Viewed->GetInventory()->HasPurgeKit();

	if (ShownHealth.Update(HealthValue))
	{
		const FLinearColor Color = HealthValue <= 25 ? TacStyle::Danger : (HealthValue <= 50 ? TacStyle::Amber : TacStyle::Text);
		Health->SetText(FText::AsNumber(HealthValue));
		Health->SetColorAndOpacity(FSlateColor(Color));
		HealthBar->SetFraction(HealthValue / UTacHealthComponent::MaxHealth);
		HealthBar->SetColor(HealthValue > 50 ? TacStyle::Accent : Color);
	}
	if (ShownArmor.Update(ArmorValue))
	{
		Armor->SetText(FText::AsNumber(ArmorValue));
		ArmorBar->SetFraction(ArmorValue / UTacHealthComponent::MaxArmor);
	}
	if (ShownGear.Update((ArmorValue > 0 ? 1 : 0) + (bHelmet ? 2 : 0) + (bKit ? 4 : 0)))
	{
		Vest->SetColorAndOpacity(ArmorValue > 0 ? TacStyle::Text : TacStyle::TextFaint);
		Helmet->SetColorAndOpacity(bHelmet ? TacStyle::Text : TacStyle::WithAlpha(TacStyle::TextFaint, 0.5f));
		SetGlyph(*Kit, bKit ? ETacGlyph::PurgeKit : ETacGlyph::None, TacStyle::Good);
	}
}

#undef LOCTEXT_NAMESPACE
