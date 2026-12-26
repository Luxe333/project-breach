#include "Match/TacMatchFormat.h"

#include "Data/TacMatchRules.h"

namespace
{
	int32 GetRegulationRounds(const UTacMatchRules& Rules)
	{
		return Rules.RoundsPerHalf * 2;
	}

	/** 0-based overtime block a round belongs to. Only valid for overtime rounds. */
	int32 GetOvertimeBlock(const UTacMatchRules& Rules, int32 RoundNumber)
	{
		return (RoundNumber - GetRegulationRounds(Rules) - 1) / FMath::Max(1, Rules.OvertimeRoundsPerHalf * 2);
	}
}

bool TacMatchFormat::IsOvertime(const UTacMatchRules& Rules, int32 RoundNumber)
{
	return Rules.OvertimeRoundsPerHalf > 0 && RoundNumber > GetRegulationRounds(Rules);
}

ETacTeam TacMatchFormat::GetAttackers(const UTacMatchRules& Rules, int32 RoundNumber)
{
	if (!IsOvertime(Rules, RoundNumber))
	{
		return RoundNumber <= Rules.RoundsPerHalf ? ETacTeam::One : ETacTeam::Two;
	}
	// Overtime starts with the sides regulation ended on, then alternates every half block.
	const int32 HalfBlock = (RoundNumber - GetRegulationRounds(Rules) - 1) / Rules.OvertimeRoundsPerHalf;
	return HalfBlock % 2 == 0 ? ETacTeam::Two : ETacTeam::One;
}

int32 TacMatchFormat::GetRoundsToWin(const UTacMatchRules& Rules, int32 RoundNumber)
{
	if (!IsOvertime(Rules, RoundNumber))
	{
		return Rules.RoundsToWin;
	}
	return Rules.RoundsPerHalf + (GetOvertimeBlock(Rules, RoundNumber) + 1) * Rules.OvertimeRoundsPerHalf + 1;
}

bool TacMatchFormat::IsMatchPoint(const UTacMatchRules& Rules, int32 RoundNumber, int32 Score)
{
	return Score == GetRoundsToWin(Rules, RoundNumber) - 1;
}

TacMatchFormat::FDecision TacMatchFormat::Decide(const UTacMatchRules& Rules, int32 RoundsPlayed, int32 ScoreOne, int32 ScoreTwo)
{
	FDecision Decision;
	const int32 Target = GetRoundsToWin(Rules, FMath::Max(1, RoundsPlayed));
	if (ScoreOne >= Target || ScoreTwo >= Target)
	{
		Decision.Next = ENextStep::MatchOver;
		Decision.Winner = ScoreOne > ScoreTwo ? ETacTeam::One : ETacTeam::Two;
		return Decision;
	}

	const int32 Regulation = GetRegulationRounds(Rules);
	if (RoundsPlayed >= Regulation && Rules.OvertimeRoundsPerHalf <= 0)
	{
		Decision.Next = ENextStep::MatchOver;
		Decision.Winner = ScoreOne == ScoreTwo ? ETacTeam::None : (ScoreOne > ScoreTwo ? ETacTeam::One : ETacTeam::Two);
		return Decision;
	}

	Decision.bStartsOvertime = RoundsPlayed >= Regulation && (RoundsPlayed - Regulation) % (Rules.OvertimeRoundsPerHalf * 2) == 0;
	if (RoundsPlayed > 0 && GetAttackers(Rules, RoundsPlayed) != GetAttackers(Rules, RoundsPlayed + 1))
	{
		Decision.Next = ENextStep::SwapSides;
	}
	return Decision;
}
