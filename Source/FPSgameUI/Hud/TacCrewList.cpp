#include "Hud/TacCrewList.h"

#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacPlayerController.h"
#include "Widgets/TacGauge.h"

UWidget* UTacCrewList::Build()
{
	Rows = Make<UVerticalBox>();
	return MakeSized(Rows, 232.f, 0.f);
}

UWidget* UTacCrewList::MakeMemberRow(const FTacTeammateInfo& Info, bool bShowFunds, const FLinearColor& SideColor)
{
	const bool bAlive = Info.Health > 0;
	const FLinearColor Ink = bAlive ? TacStyle::Text : TacStyle::TextFaint;

	UTextBlock* Name = MakeText(FText::FromString(Info.Player->GetPlayerName()), ETacFont::Strong, 10.5f, Ink);
	Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	UHorizontalBox* Top = Make<UHorizontalBox>();
	Add(Top, Name, FMargin(), VAlign_Center, 1.f);
	if (Info.bHasCore)
	{
		Add(Top, MakeGlyph(ETacGlyph::Core, 14.f, TacStyle::Amber), FMargin(4.f, 0.f));
	}
	if (Info.bPurgeKit)
	{
		Add(Top, MakeGlyph(ETacGlyph::PurgeKit, 14.f, TacStyle::Good), FMargin(4.f, 0.f));
	}
	if (bShowFunds)
	{
		Add(Top, MakeText(TacStyle::FormatFunds(Info.Funds), ETacFont::Display, 10.5f, TacStyle::Good), FMargin(6.f, 0.f, 0.f, 0.f));
	}
	if (const UTacItemDefinition* Weapon = bAlive ? UTacContent::Get().GetCatalog().GetItem(Info.WeaponIndex) : nullptr)
	{
		UImage* Icon = MakeItemIcon(17.f, TacStyle::TextDim);
		SetItemIcon(*Icon, Weapon, 17.f);
		Add(Top, Icon, FMargin(8.f, 0.f, 0.f, 0.f));
	}

	UTacGauge* Health = Make<UTacGauge>();
	Health->Setup(212.f, 3.f, 1);
	Health->SetColor(Info.Health <= 25 ? TacStyle::Danger : (Info.Health <= 50 ? TacStyle::Amber : SideColor));
	Health->SetFraction(Info.Health / 100.f);

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeSized(Top, 0.f, 20.f));
	Add(Column, Health, FMargin(0.f, 2.f, 0.f, 0.f));
	return MakePlate(Column, TacStyle::WithAlpha(TacStyle::Plate, bAlive ? 0.8f : 0.4f), FMargin(10.f, 3.f, 10.f, 4.f));
}

void UTacCrewList::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	const UTacTeamViewComponent* View = Context.Controller ? Context.Controller->GetTeamView() : nullptr;
	const bool bShow = View && Context.Match && Tac::IsPlayingTeam(Context.Team);
	ShowElement(bShow);
	if (!bShow)
	{
		return;
	}
	const bool bFunds = Context.Match->IsBuyPeriod() && !Context.Match->IsPractice() && Context.Match->GetPhase() != ETacMatchPhase::Warmup;
	const TArray<FTacTeammateInfo>& Members = View->GetTeammates();
	if (Members == Shown && bFunds == bShownFunds && Context.Side == ShownSide)
	{
		return;
	}
	Shown = Members;
	bShownFunds = bFunds;
	ShownSide = Context.Side;

	Rows->ClearChildren();
	for (const FTacTeammateInfo& Info : Members)
	{
		// The player's own state has its own panel.
		if (Info.Player && Info.Player != Context.Self)
		{
			Add(Rows, MakeMemberRow(Info, bFunds, TacStyle::GetSideColor(Context.Side)), FMargin(0.f, 0.f, 0.f, 3.f));
		}
	}
}
