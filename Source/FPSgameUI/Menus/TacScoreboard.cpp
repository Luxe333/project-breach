#include "Menus/TacScoreboard.h"

#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacPlayerController.h"
#include "Player/TacTeamView.h"
#include "Settings/TacProjectSettings.h"

#define LOCTEXT_NAMESPACE "TacScoreboard"

namespace
{
	constexpr double RefreshInterval = 0.25;
	constexpr float BoardWidth = 1060.f;
	constexpr float NarrowCell = 56.f;
	constexpr float WideCell = 78.f;
	constexpr float ScoreCell = 60.f;

	ETacGlyph GlyphOf(ETacRoundEndReason Reason)
	{
		switch (Reason)
		{
		case ETacRoundEndReason::BreachCompleted:	return ETacGlyph::Core;
		case ETacRoundEndReason::BreachPurged:		return ETacGlyph::PurgeKit;
		case ETacRoundEndReason::TimeExpired:		return ETacGlyph::Lock;
		default:									return ETacGlyph::Skull;
		}
	}
}

UWidget* UTacScoreboard::Build()
{
	MapName = MakeText(FText::GetEmpty(), ETacFont::Display, 22.f);
	RulesName = MakeText(FText::GetEmpty(), ETacFont::Body, 12.f, TacStyle::TextDim, ETextJustify::Right);
	UHorizontalBox* Top = Make<UHorizontalBox>();
	Add(Top, MapName, FMargin(), VAlign_Center, 1.f);
	Add(Top, RulesName);
	Header = Top;

	TeamOne = Make<UVerticalBox>();
	TeamTwo = Make<UVerticalBox>();
	Timeline = Make<UHorizontalBox>();

	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Header, FMargin(0.f, 0.f, 0.f, 10.f));
	Add(Column, TeamOne);
	Add(Column, Timeline, FMargin(0.f, 10.f), HAlign_Center);
	Add(Column, TeamTwo);
	Plate = MakePlate(Column, TacStyle::PlateSolid, FMargin(24.f, 16.f));

	UOverlay* Root = Make<UOverlay>();
	Add(Root, MakeSized(Plate, BoardWidth, 0.f), HAlign_Center, VAlign_Center);
	return Root;
}

void UTacScoreboard::SetEmbedded()
{
	Plate->SetBrushColor(FLinearColor::Transparent);
	SetShown(*Header, false);
}

UWidget* UTacScoreboard::MakeCell(const FText& Text, float Width, const FLinearColor& Color, bool bStrong)
{
	return MakeSized(MakeText(Text, bStrong ? ETacFont::Display : ETacFont::Body, bStrong ? 14.f : 12.f, Color, ETextJustify::Center), Width, 0.f);
}

UWidget* UTacScoreboard::MakeHeaderRow(ETacTeam Team)
{
	const ATacGameState& Match = *GetMatchState();
	const ETacSide Side = Match.GetSideOf(Team);
	const FLinearColor Color = TacStyle::GetSideColor(Side);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeGlyph(Side == ETacSide::Attack ? ETacGlyph::Cutwater : ETacGlyph::Tidewall, 22.f, Color), FMargin(0.f, 0.f, 10.f, 0.f));
	Add(Row, MakeText(TacStyle::GetSideName(Side), ETacFont::Display, 17.f, Color), FMargin(), VAlign_Center, 1.f);
	const TPair<FText, float> Columns[] = {
		{ LOCTEXT("Funds", "FUNDS"), WideCell }, { LOCTEXT("Score", "SCORE"), NarrowCell }, { LOCTEXT("Kills", "K"), NarrowCell },
		{ LOCTEXT("Deaths", "D"), NarrowCell }, { LOCTEXT("Assists", "A"), NarrowCell }, { LOCTEXT("Damage", "DMG"), WideCell },
		{ LOCTEXT("Headshots", "HS"), NarrowCell }, { LOCTEXT("Objectives", "OBJ"), NarrowCell }, { LOCTEXT("Ping", "PING"), NarrowCell } };
	for (const TPair<FText, float>& Entry : Columns)
	{
		Add(Row, MakeSized(MakeText(Entry.Key, ETacFont::Label, 7.5f, TacStyle::TextFaint, ETextJustify::Center), Entry.Value, 0.f));
	}
	Add(Row, MakeSized(MakeText(FText::AsNumber(Match.GetScore(Team)), ETacFont::Display, 24.f, Color, ETextJustify::Right), ScoreCell, 0.f));
	return Row;
}

UWidget* UTacScoreboard::MakePlayerRow(const ATacPlayerState& Player, bool bShowFunds)
{
	const ATacGameState& Match = *GetMatchState();
	const FTacCombatStats& Stats = Player.GetStats();
	const bool bSelf = &Player == GetMatchPlayer();
	const bool bRound = Tac::IsRoundActive(Match.GetPhase()) || Match.GetPhase() == ETacMatchPhase::Debrief;
	const bool bAlive = !bRound || Player.IsAliveInRound();
	const FLinearColor Ink = bAlive ? TacStyle::Text : TacStyle::TextFaint;

	UTextBlock* Name = MakeText(FText::FromString(Player.GetPlayerName()), ETacFont::Strong, 12.5f, bSelf ? TacStyle::Accent : Ink);
	Name->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeSized(MakeGlyph(bAlive ? ETacGlyph::None : ETacGlyph::Skull, 13.f, TacStyle::TextFaint), 22.f, 0.f));
	Add(Row, Name, FMargin(), VAlign_Center, 1.f);
	if (Stats.Standouts > 0)
	{
		Add(Row, MakeGlyph(ETacGlyph::Star, 12.f, TacStyle::Amber));
		Add(Row, MakeText(FText::AsNumber(Stats.Standouts), ETacFont::Strong, 10.5f, TacStyle::Amber), FMargin(3.f, 0.f, 8.f, 0.f));
	}

	// Funds come from the team view: those of the other team are not known to this machine at all.
	const FTacTeammateInfo* Info = bShowFunds ? GetMatchController()->GetTeamView()->Find(&Player) : nullptr;
	Add(Row, MakeCell(Info ? FText::AsNumber(Info->Funds) : FText::GetEmpty(), WideCell, TacStyle::Good));
	Add(Row, MakeCell(FText::AsNumber(Player.GetCombatScore()), NarrowCell, Ink, true));
	Add(Row, MakeCell(FText::AsNumber(Stats.Kills), NarrowCell, Ink));
	Add(Row, MakeCell(FText::AsNumber(Stats.Deaths), NarrowCell, Ink));
	Add(Row, MakeCell(FText::AsNumber(Stats.Assists), NarrowCell, Ink));
	Add(Row, MakeCell(FText::AsNumber(Stats.Damage), WideCell, Ink));
	Add(Row, MakeCell(Stats.Kills > 0 ? FText::AsPercent(static_cast<float>(Stats.HeadshotKills) / Stats.Kills) : INVTEXT("-"), NarrowCell, TacStyle::TextDim));
	Add(Row, MakeCell(FText::AsNumber(Stats.Objectives), NarrowCell, TacStyle::TextDim));
	Add(Row, MakeCell(Player.IsABot() ? LOCTEXT("Bot", "BOT") : FText::AsNumber(FMath::RoundToInt(Player.GetPingInMilliseconds())), NarrowCell, TacStyle::TextDim));
	Add(Row, MakeSpace(ScoreCell - 12.f, 1.f));
	return MakePlate(Row, bSelf ? TacStyle::PlateHover : TacStyle::PlateRaised, FMargin(12.f, 4.f));
}

void UTacScoreboard::FillTeam(UVerticalBox* Column, ETacTeam Team)
{
	Column->ClearChildren();
	Add(Column, MakeHeaderRow(Team), FMargin(12.f, 0.f, 0.f, 4.f));
	const ATacPlayerState* Self = GetMatchPlayer();
	const ATacGameState* Match = GetMatchState();
	const bool bFunds = Self && Self->GetTeam() == Team && !Match->IsPractice() && Match->GetPhase() != ETacMatchPhase::Warmup;
	for (const ATacPlayerState* Player : Match->GetTeamPlayers(Team))
	{
		Add(Column, MakePlayerRow(*Player, bFunds), FMargin(0.f, 0.f, 0.f, 2.f));
	}
}

void UTacScoreboard::FillTimeline(ETacTeam Top)
{
	Timeline->ClearChildren();
	const ATacGameState& Match = *GetMatchState();
	const int32 Half = Match.GetRules().RoundsPerHalf;
	for (const FTacRoundResult& Round : Match.GetHistory())
	{
		// Two lines, one per team: the mark sits on the winner's line and shows how the round was won.
		const FLinearColor Color = TacStyle::GetSideColor(Round.WinningSide);
		UVerticalBox* Cell = Make<UVerticalBox>();
		for (const ETacTeam Team : { Top, Tac::OtherTeam(Top) })
		{
			UWidget* Mark = Round.WinningTeam == Team ? static_cast<UWidget*>(MakeGlyph(GlyphOf(Round.Reason), 16.f, Color)) : MakeSpace(16.f, 16.f);
			Add(Cell, MakeSized(Mark, 16.f, 16.f), FMargin(0.f, 2.f), HAlign_Center);
		}
		Add(Timeline, MakePlate(Cell, TacStyle::PlateRaised, FMargin(5.f, 2.f)), FMargin(1.f, 0.f, Round.RoundNumber == Half ? 14.f : 1.f, 0.f));
	}
}

uint32 UTacScoreboard::HashState() const
{
	const ATacGameState* Match = GetMatchState();
	uint32 State = HashCombineFast(GetTypeHash(static_cast<int32>(Match->GetPhase())), GetTypeHash(Match->GetHistory().Num()));
	for (const APlayerState* Entry : Match->PlayerArray)
	{
		const ATacPlayerState* Player = Cast<ATacPlayerState>(Entry);
		if (!Player)
		{
			continue;
		}
		const FTacCombatStats& Stats = Player->GetStats();
		const int32 Values[] = { static_cast<int32>(Player->GetTeam()), Player->IsAliveInRound() ? 1 : 0, Stats.Kills, Stats.Deaths, Stats.Assists, Stats.Damage,
			Stats.Objectives, Stats.Standouts, FMath::RoundToInt(Player->GetPingInMilliseconds() / 5.f) };
		for (const int32 Value : Values)
		{
			State = HashCombineFast(State, GetTypeHash(Value));
		}
		State = HashCombineFast(State, GetTypeHash(Player->GetPlayerName()));
	}
	for (const FTacTeammateInfo& Info : GetMatchController()->GetTeamView()->GetTeammates())
	{
		State = HashCombineFast(State, GetTypeHash(Info.Funds));
	}
	return State;
}

void UTacScoreboard::Refresh()
{
	const ATacGameState* Match = GetMatchState();
	// Rebuilding a table is not free, so it only happens if something visible changed.
	if (!Match || !GetMatchController() || !ShownState.Update(HashState()))
	{
		return;
	}

	const FString ShortName = UWorld::RemovePIEPrefix(GetWorld()->GetMapName());
	const FTacMapEntry* Map = UTacProjectSettings::Get().Maps.FindByPredicate([&ShortName](const FTacMapEntry& Entry) { return Entry.Map.GetAssetName() == ShortName; });
	MapName->SetText(Map ? Map->DisplayName.ToUpper() : FText::FromString(ShortName));
	RulesName->SetText(FText::Format(LOCTEXT("Rules", "{0}, first to {1}"), Match->GetRules().DisplayName, Match->GetRules().RoundsToWin));

	const ATacPlayerState* Self = GetMatchPlayer();
	const ETacTeam Top = Self && Tac::IsPlayingTeam(Self->GetTeam()) ? Self->GetTeam() : ETacTeam::One;
	FillTeam(TeamOne, Top);
	FillTeam(TeamTwo, Tac::OtherTeam(Top));
	FillTimeline(Top);
}

void UTacScoreboard::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= NextRefresh)
	{
		NextRefresh = Now + RefreshInterval;
		Refresh();
	}
}

#undef LOCTEXT_NAMESPACE
