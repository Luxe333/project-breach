#include "Menus/TacRoundReport.h"

#include "Cosmetics/TacLocker.h"
#include "Engine/World.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Match/TacTravel.h"
#include "Menus/TacScoreboard.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacProjectSettings.h"
#include "Widgets/TacControls.h"

#define LOCTEXT_NAMESPACE "TacReport"

UWidget* UTacRoundReport::Build()
{
	// Round
	Emblem = MakeGlyph(ETacGlyph::Mark, 58.f);
	Title = MakeText(FText::GetEmpty(), ETacFont::Display, 34.f);
	Reason = MakeText(FText::GetEmpty(), ETacFont::Body, 14.f);
	Standout = MakeText(FText::GetEmpty(), ETacFont::Body, 12.f, TacStyle::Amber);
	OwnRound = MakeText(FText::GetEmpty(), ETacFont::Body, 12.f, TacStyle::TextDim);
	Income = Make<UVerticalBox>();

	UVerticalBox* Lines = Make<UVerticalBox>();
	Add(Lines, Title);
	Add(Lines, Reason, FMargin(0.f, 0.f, 0.f, 10.f));
	Add(Lines, Standout);
	Add(Lines, OwnRound, FMargin(0.f, 3.f, 0.f, 0.f));
	CoinText = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f, TacStyle::Amber);
	UHorizontalBox* Coins = Make<UHorizontalBox>();
	Add(Coins, MakeGlyph(ETacGlyph::Coin, 15.f, TacStyle::Amber), FMargin(0.f, 0.f, 6.f, 0.f));
	Add(Coins, CoinText);
	CoinLine = Coins;
	Add(Lines, CoinLine, FMargin(0.f, 8.f, 0.f, 0.f));
	SetShown(*CoinLine, false);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, Emblem, FMargin(0.f, 0.f, 22.f, 0.f));
	Add(Row, Lines, FMargin(), VAlign_Center, 1.f);
	Add(Row, MakeRule(1.f, 92.f), FMargin(22.f, 0.f), VAlign_Center);
	Add(Row, MakeSized(Income, 230.f, 0.f));
	RoundPanel = MakeSized(MakePlate(Row, TacStyle::PlateSolid, FMargin(26.f, 18.f)), 820.f, 0.f);

	// Match
	Verdict = MakeText(FText::GetEmpty(), ETacFont::Display, 60.f, TacStyle::Text, ETextJustify::Center);
	FinalScore = MakeText(FText::GetEmpty(), ETacFont::Display, 26.f, TacStyle::TextDim, ETextJustify::Center);
	NextMatch = MakeText(FText::GetEmpty(), ETacFont::Body, 12.f, TacStyle::TextDim, ETextJustify::Center);
	Board = Make<UTacScoreboard>();
	Board->SetEmbedded();
	Rematch = Make<UTacButton>();
	Rematch->SetLabel(LOCTEXT("Rematch", "REMATCH"));
	Rematch->SetPrimary(true);
	Rematch->OnPressed = [this]()
	{
		if (ATacPlayerController* Controller = GetMatchController())
		{
			Controller->ServerRequestRematch();
		}
	};
	UTacButton* Leave = Make<UTacButton>();
	Leave->SetLabel(LOCTEXT("Leave", "MAIN MENU"));
	Leave->OnPressed = [this]() { TacTravel::ToMenu(this); };
	UHorizontalBox* Buttons = Make<UHorizontalBox>();
	Add(Buttons, MakeSized(Rematch, 220.f, 0.f), FMargin(6.f, 0.f));
	Add(Buttons, MakeSized(Leave, 220.f, 0.f), FMargin(6.f, 0.f));

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Verdict, FMargin(), HAlign_Center);
	Add(Column, FinalScore, FMargin(0.f, 0.f, 0.f, 10.f), HAlign_Center);
	Add(Column, Board, FMargin(), HAlign_Center);
	MatchCoins = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f, TacStyle::Amber, ETextJustify::Center);
	Add(Column, MatchCoins, FMargin(0.f, 12.f, 0.f, 0.f), HAlign_Center);
	Add(Column, Buttons, FMargin(0.f, 18.f, 0.f, 8.f), HAlign_Center);
	Add(Column, NextMatch, FMargin(), HAlign_Center);
	UOverlay* Full = Make<UOverlay>();
	Add(Full, MakeRule(1.f, 1.f, TacStyle::Scrim));
	Add(Full, Column, HAlign_Center, VAlign_Center);
	MatchPanel = Full;

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Place(Canvas, RoundPanel, FVector2D(0.5, 0.0), FVector2D(0.5, 0.0), FVector2D(0.0, 150.0));
	Stretch(Canvas, MatchPanel);
	return Canvas;
}

void UTacRoundReport::AddIncome(const FText& Label, int32 Amount, bool bTotal)
{
	const FLinearColor Color = Amount < 0 ? TacStyle::Danger : (Amount > 0 ? TacStyle::Good : TacStyle::TextFaint);
	FNumberFormattingOptions Signed;
	Signed.SetAlwaysSign(true);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeText(Label, bTotal ? ETacFont::Strong : ETacFont::Body, 12.f, bTotal ? TacStyle::Text : TacStyle::TextDim), FMargin(), VAlign_Center, 1.f);
	Add(Row, MakeText(FText::AsNumber(Amount, &Signed), ETacFont::Display, bTotal ? 17.f : 13.f, Color, ETextJustify::Right));
	Add(Income, Row, FMargin(0.f, bTotal ? 5.f : 0.f, 0.f, 2.f));
}

void UTacRoundReport::FillIncome()
{
	const ATacPlayerState* Self = GetMatchPlayer();
	Income->ClearChildren();
	SetShown(*Income, Self && Tac::IsPlayingTeam(Self->GetTeam()));
	if (!Self)
	{
		return;
	}
	const FTacIncome& Report = Self->GetIncome();
	AddIncome(LOCTEXT("IncomeRound", "Round"), Report.RoundReward);
	AddIncome(LOCTEXT("IncomeCombat", "Combat"), Report.CombatReward);
	AddIncome(LOCTEXT("IncomeObjective", "Objective"), Report.ObjectiveReward);
	AddIncome(LOCTEXT("IncomeSpent", "Spent"), -Report.Spent);
	AddIncome(UTacProjectSettings::Get().CurrencySuffix, Report.GetNet(), true);

	const FTacCombatStats& Stats = Self->GetStats();
	OwnRound->SetText(FText::Format(LOCTEXT("Own", "Your match: {0} / {1} / {2}, {3} damage"), Stats.Kills, Stats.Deaths, Stats.Assists, Stats.Damage));
}

void UTacRoundReport::ShowRound(const FTacRoundResult& Result)
{
	const ATacPlayerState* Self = GetMatchPlayer();
	const bool bPlaying = Self && Tac::IsPlayingTeam(Self->GetTeam());
	const FLinearColor Color = TacStyle::GetSideColor(Result.WinningSide);
	SetGlyph(*Emblem, Result.WinningSide == ETacSide::Attack ? ETacGlyph::Cutwater : ETacGlyph::Tidewall, Color);
	Title->SetText(!bPlaying ? FText::Format(LOCTEXT("SideWins", "{0} WIN"), TacStyle::GetSideName(Result.WinningSide))
		: (Self->GetTeam() == Result.WinningTeam ? LOCTEXT("Won", "ROUND WON") : LOCTEXT("Lost", "ROUND LOST")));
	Title->SetColorAndOpacity(FSlateColor(Color));
	Reason->SetText(TacStyle::DescribeReason(Result.Reason));

	SetShown(*Standout, Result.Standout != nullptr);
	if (Result.Standout)
	{
		const FText Name = FText::FromString(Result.Standout->GetPlayerName());
		Standout->SetText(Result.bStandoutForObjective ? FText::Format(LOCTEXT("StandoutObjective", "Standout: {0}, for the objective"), Name)
			: FText::Format(LOCTEXT("StandoutCombat", "Standout: {0}"), Name));
	}
	FillIncome();
	FillUntil = GetWorld()->GetRealTimeSeconds() + 2.0;

	SetShown(*RoundPanel, true);
	SetShown(*MatchPanel, false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UTacRoundReport::ShowMatch()
{
	const ATacGameState* Match = GetMatchState();
	const ATacPlayerState* Self = GetMatchPlayer();
	if (!Match)
	{
		return;
	}
	const bool bPlaying = Self && Tac::IsPlayingTeam(Self->GetTeam());
	const ETacTeam Own = bPlaying ? Self->GetTeam() : ETacTeam::One;
	const int32 OwnScore = Match->GetScore(Own);
	const int32 OtherScore = Match->GetScore(Tac::OtherTeam(Own));
	if (OwnScore == OtherScore)
	{
		Verdict->SetText(LOCTEXT("Draw", "DRAW"));
		Verdict->SetColorAndOpacity(FSlateColor(TacStyle::Text));
	}
	else if (bPlaying)
	{
		Verdict->SetText(OwnScore > OtherScore ? LOCTEXT("Victory", "VICTORY") : LOCTEXT("Defeat", "DEFEAT"));
		Verdict->SetColorAndOpacity(FSlateColor(OwnScore > OtherScore ? TacStyle::Accent : TacStyle::Danger));
	}
	else
	{
		Verdict->SetText(LOCTEXT("Over", "MATCH OVER"));
		Verdict->SetColorAndOpacity(FSlateColor(TacStyle::Text));
	}
	FinalScore->SetText(FText::Format(LOCTEXT("Score", "{0} : {1}"), OwnScore, OtherScore));

	const UTacLockerSubsystem* Locker = UTacLockerSubsystem::Get(this);
	const int32 Earned = Locker ? Locker->GetMatchCoins() : 0;
	MatchCoins->SetText(FText::Format(LOCTEXT("MatchCoins", "{0} earned this match, {1} in your locker"), TacStyle::FormatCoins(Earned), Locker ? Locker->GetLocker().GetCoins() : 0));
	SetShown(*MatchCoins, bPlaying && Earned > 0);

	// Only whoever hosts may restart early; everybody else waits for the server.
	SetShown(*Rematch, GetWorld()->GetNetMode() != NM_Client);
	ShownSeconds.Invalidate();
	SetShown(*RoundPanel, false);
	SetShown(*MatchPanel, true);
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UTacRoundReport::Hide()
{
	SetVisibility(ESlateVisibility::Collapsed);
	SetShown(*CoinLine, false);
}

void UTacRoundReport::ShowCoins(int32 Amount, int32 Kills)
{
	CoinText->SetText(Kills > 0
		? FText::Format(LOCTEXT("CoinsKills", "+{0} for your locker ({1} {1}|plural(one=elimination,other=eliminations))"), TacStyle::FormatCoins(Amount), Kills)
		: FText::Format(LOCTEXT("CoinsRound", "+{0} for your locker"), TacStyle::FormatCoins(Amount)));
	SetShown(*CoinLine, Amount > 0);
}

void UTacRoundReport::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now < FillUntil && Now >= NextFill)
	{
		NextFill = Now + 0.25;
		FillIncome();
	}
	const ATacGameState* Match = GetMatchState();
	if (Match && Match->GetPhase() == ETacMatchPhase::MatchOver && ShownSeconds.Update(FMath::CeilToInt(Match->GetPhaseTimeRemaining())))
	{
		NextMatch->SetText(FText::Format(LOCTEXT("Next", "Next match in {0} s"), FMath::CeilToInt(Match->GetPhaseTimeRemaining())));
	}
}

#undef LOCTEXT_NAMESPACE
