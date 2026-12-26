#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"

class UTacMatchRules;

/**
 * Match format as pure functions of the rules and the score. There is no hidden state: which team attacks in round 23
 * is always the same answer, which makes half-time, overtime and late joins trivially consistent.
 */
namespace TacMatchFormat
{
	enum class ENextStep : uint8
	{
		NextRound,
		SwapSides,
		MatchOver
	};

	struct FDecision
	{
		ENextStep Next = ENextStep::NextRound;
		/** Winner when the match is over. None = draw. */
		ETacTeam Winner = ETacTeam::None;
		/** The next round is the first one of an overtime block. */
		bool bStartsOvertime = false;
	};

	/** Decide what follows after RoundsPlayed completed rounds. */
	FPSGAME_API FDecision Decide(const UTacMatchRules& Rules, int32 RoundsPlayed, int32 ScoreOne, int32 ScoreTwo);

	/** Team that attacks in a round (1-based). */
	FPSGAME_API ETacTeam GetAttackers(const UTacMatchRules& Rules, int32 RoundNumber);

	FPSGAME_API bool IsOvertime(const UTacMatchRules& Rules, int32 RoundNumber);

	/** Rounds a team needs to win the match, given the round being played. Grows with every overtime block. */
	FPSGAME_API int32 GetRoundsToWin(const UTacMatchRules& Rules, int32 RoundNumber);

	/** True if one more won round ends the match. */
	FPSGAME_API bool IsMatchPoint(const UTacMatchRules& Rules, int32 RoundNumber, int32 Score);
}
