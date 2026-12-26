#include "Hud/TacMatchStrip.h"

#include "Data/TacMatchRules.h"
#include "Match/TacGameState.h"
#include "Match/TacMatchFormat.h"
#include "Match/TacPlayerState.h"
#include "Objectives/TacObjectiveSite.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacMatchStrip"

UWidget* UTacMatchStrip::BuildSide(FSide& Side, bool bLeft)
{
	Side.Score = MakeText(FText::AsNumber(0), ETacFont::Display, 26.f, TacStyle::OnAccent, ETextJustify::Center);
	Side.Plate = MakePlate(Side.Score, TacStyle::TextDim, FMargin(0.f, 3.f));
	Side.Emblem = MakeGlyph(ETacGlyph::None, 22.f);
	Side.Pips = Make<UHorizontalBox>();

	UHorizontalBox* Row = Make<UHorizontalBox>();
	UWidget* const Parts[] = { MakeSized(Side.Plate, 48.f, 40.f), Side.Emblem, Side.Pips };
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Add(Row, Parts[bLeft ? Index : 2 - Index], FMargin(6.f, 0.f));
	}
	return MakePlate(Row, TacStyle::Plate, FMargin(0.f));
}

UWidget* UTacMatchStrip::Build()
{
	Clock = MakeText(FText::GetEmpty(), ETacFont::Display, 27.f, TacStyle::Text, ETextJustify::Center);
	Caption = MakeText(FText::GetEmpty(), ETacFont::Label, 8.5f, TacStyle::TextDim, ETextJustify::Center);
	Tide = Make<UTacGauge>();
	Tide->Setup(150.f, 3.f, 1);
	Tide->SetCentred(true);

	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, BuildSide(Own, true));
	Add(Row, MakeSized(MakePlate(Clock, TacStyle::PlateSolid, FMargin(0.f, 1.f)), 150.f, 40.f));
	Add(Row, BuildSide(Other, false));

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Row, FMargin(), HAlign_Center);
	Add(Column, Tide, FMargin(), HAlign_Center);
	Add(Column, Caption, FMargin(0.f, 5.f, 0.f, 0.f), HAlign_Center);
	return Column;
}

void UTacMatchStrip::RefreshSide(FSide& Side, const ATacGameState& Match, ETacTeam Team)
{
	const ETacSide Role = Match.GetSideOf(Team);
	const FLinearColor Color = TacStyle::GetSideColor(Role);
	if (Side.ShownScore.Update(Match.GetScore(Team) * 4 + static_cast<int32>(Role)))
	{
		Side.Score->SetText(FText::AsNumber(Match.GetScore(Team)));
		Side.Plate->SetBrushColor(Color);
		SetGlyph(*Side.Emblem, Role == ETacSide::Attack ? ETacGlyph::Cutwater : (Role == ETacSide::Defense ? ETacGlyph::Tidewall : ETacGlyph::None), Color);
	}

	// One pip per player, the fallen ones hollowed out. Packed into one number to notice changes cheaply.
	const TArray<ATacPlayerState*> Players = Match.GetTeamPlayers(Team);
	int32 Alive = 0;
	for (const ATacPlayerState* Player : Players)
	{
		Alive += Player->IsAliveInRound() ? 1 : 0;
	}
	if (Side.ShownPips.Update(Players.Num() * 256 + Alive * 4 + static_cast<int32>(Role)))
	{
		Side.Pips->ClearChildren();
		for (int32 Index = 0; Index < Players.Num(); ++Index)
		{
			Add(Side.Pips, MakeRule(6.f, 18.f, Index < Alive ? Color : TacStyle::Rule), FMargin(2.f, 0.f));
		}
	}
}

void UTacMatchStrip::RefreshClock(const ATacGameState& Match, ETacTeam OwnTeam)
{
	const ETacMatchPhase Phase = Match.GetPhase();
	const float Remaining = Match.GetPhaseTimeRemaining();
	const float Total = Remaining + Match.GetPhaseTimeElapsed();
	const bool bBreach = Phase == ETacMatchPhase::Breach;

	FLinearColor Color = TacStyle::Text;
	float Level = Total > 0.f ? Remaining / Total : 0.f;
	if (bBreach)
	{
		// The time until the breach is never shown: players have to judge it by the Core's beeping.
		const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * UE_TWO_PI);
		Color = FMath::Lerp(TacStyle::Amber, TacStyle::Danger, Pulse);
		Level = 1.f;
		if (ShownTenths.Update(-2))
		{
			Clock->SetText(LOCTEXT("Breach", "BREACH"));
		}
	}
	else if (Remaining <= 0.f)
	{
		if (ShownTenths.Update(-1))
		{
			Clock->SetText(LOCTEXT("NoClock", "--:--"));
		}
	}
	else
	{
		// Whole seconds until the last ten, tenths after that.
		const int32 Shown = Remaining < 10.f ? FMath::FloorToInt(Remaining * 10.f) : FMath::CeilToInt(Remaining) * 10 + 10000;
		if (ShownTenths.Update(Shown))
		{
			Clock->SetText(TacStyle::FormatClock(Remaining));
		}
		Color = Phase == ETacMatchPhase::Live && Remaining < 10.f ? TacStyle::Danger : (Phase == ETacMatchPhase::Live && Remaining < 30.f ? TacStyle::Amber : TacStyle::Text);
	}
	Clock->SetColorAndOpacity(FSlateColor(Color));
	Tide->SetFraction(Level);
	Tide->SetColor(bBreach ? Color : (Color == TacStyle::Text ? TacStyle::Accent : Color));

	FText Text;
	switch (Phase)
	{
	case ETacMatchPhase::WaitingForPlayers:	Text = LOCTEXT("Waiting", "WAITING FOR PLAYERS"); break;
	case ETacMatchPhase::Warmup:			Text = Match.IsPractice() ? LOCTEXT("Practice", "PRACTICE") : LOCTEXT("Warmup", "WARM-UP"); break;
	case ETacMatchPhase::Halftime:			Text = TacMatchFormat::IsOvertime(Match.GetRules(), Match.GetRoundNumber() + 1) ? LOCTEXT("OvertimeBreak", "OVERTIME") : LOCTEXT("Halftime", "HALF-TIME"); break;
	case ETacMatchPhase::MatchOver:			Text = LOCTEXT("Over", "MATCH OVER"); break;
	case ETacMatchPhase::Breach:
	{
		const ATacObjectiveSite* Site = ATacObjectiveSite::FindById(GetWorld(), Match.GetCoreStatus().SiteId);
		Text = FText::Format(LOCTEXT("SeatedAt", "CORE SEATED: {0}"), Site ? Site->GetDisplayName().ToUpper() : FText::GetEmpty());
		break;
	}
	default:
	{
		const UTacMatchRules& Rules = Match.GetRules();
		const bool bOwnPoint = TacMatchFormat::IsMatchPoint(Rules, Match.GetRoundNumber(), Match.GetScore(OwnTeam));
		const bool bOtherPoint = TacMatchFormat::IsMatchPoint(Rules, Match.GetRoundNumber(), Match.GetScore(Tac::OtherTeam(OwnTeam)));
		const FText Round = TacMatchFormat::IsOvertime(Rules, Match.GetRoundNumber()) ? LOCTEXT("Overtime", "OVERTIME") : FText::Format(LOCTEXT("Round", "ROUND {0}"), Match.GetRoundNumber());
		const FText Stage = Phase == ETacMatchPhase::Staging ? LOCTEXT("Staging", "SUPPLY") : (bOwnPoint || bOtherPoint ? LOCTEXT("MatchPoint", "MATCH POINT") : FText::GetEmpty());
		Text = Stage.IsEmpty() ? Round : FText::Format(LOCTEXT("RoundStage", "{0}  /  {1}"), Round, Stage);
		break;
	}
	}
	if (ShownCaption.Update(Text.ToString()))
	{
		Caption->SetText(Text);
	}
}

void UTacMatchStrip::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	ShowElement(Context.Match != nullptr);
	if (!Context.Match)
	{
		return;
	}
	// The player's own team is always on the left. Observers see team one there.
	const ETacTeam Left = Tac::IsPlayingTeam(Context.Team) ? Context.Team : ETacTeam::One;
	RefreshSide(Own, *Context.Match, Left);
	RefreshSide(Other, *Context.Match, Tac::OtherTeam(Left));
	RefreshClock(*Context.Match, Left);
}

#undef LOCTEXT_NAMESPACE
