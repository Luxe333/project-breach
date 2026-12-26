#include "Data/TacMatchRules.h"
#include "Economy/TacEconomy.h"
#include "Match/TacMatchFormat.h"
#include "Misc/AutomationTest.h"
#include "Objectives/TacBreachCore.h"
#include "Objectives/TacObjectiveRules.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	FTacRoundSnapshot Alive(int32 Attackers, int32 Defenders)
	{
		FTacRoundSnapshot Snapshot;
		Snapshot.AttackersAlive = Attackers;
		Snapshot.DefendersAlive = Defenders;
		return Snapshot;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRoundDecisionTest, "FPSgame.Match.RoundDecision", TestFlags)
bool FTacRoundDecisionTest::RunTest(const FString&)
{
	const auto Expect = [this](const TCHAR* What, const FTacRoundSnapshot& Snapshot, ETacSide Winner, ETacRoundEndReason Reason)
	{
		const FTacRoundOutcome Outcome = UTacBreachRules::Decide(Snapshot);
		TestTrue(What, Outcome.Winner == Winner && Outcome.Reason == Reason);
	};

	Expect(TEXT("Round goes on while both sides live"), Alive(3, 2), ETacSide::None, ETacRoundEndReason::None);
	Expect(TEXT("Attackers eliminated"), Alive(0, 2), ETacSide::Defense, ETacRoundEndReason::AttackersEliminated);
	Expect(TEXT("Defenders eliminated"), Alive(2, 0), ETacSide::Attack, ETacRoundEndReason::DefendersEliminated);
	Expect(TEXT("Mutual elimination without a Core goes to the defence"), Alive(0, 0), ETacSide::Defense, ETacRoundEndReason::AttackersEliminated);

	FTacRoundSnapshot Timeout = Alive(3, 3);
	Timeout.bTimeExpired = true;
	Expect(TEXT("Time runs out"), Timeout, ETacSide::Defense, ETacRoundEndReason::TimeExpired);

	FTacRoundSnapshot Seated = Alive(0, 1);
	Seated.bCoreSeated = true;
	Expect(TEXT("Dead attackers do not stop a seated Core"), Seated, ETacSide::None, ETacRoundEndReason::None);
	Seated.bTimeExpired = true;
	Expect(TEXT("The round clock is irrelevant once the Core is seated"), Seated, ETacSide::None, ETacRoundEndReason::None);
	Seated.bCorePurged = true;
	Expect(TEXT("Purge wins for the defence"), Seated, ETacSide::Defense, ETacRoundEndReason::BreachPurged);

	FTacRoundSnapshot Breached = Alive(0, 0);
	Breached.bCoreSeated = true;
	Breached.bBreachCompleted = true;
	Expect(TEXT("Completed breach wins even if everybody is dead"), Breached, ETacSide::Attack, ETacRoundEndReason::BreachCompleted);

	FTacRoundSnapshot Lonely = Alive(2, 0);
	Lonely.bDefendersPresent = false;
	Expect(TEXT("An empty team cannot be eliminated"), Lonely, ETacSide::None, ETacRoundEndReason::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacMatchFormatTest, "FPSgame.Match.Format", TestFlags)
bool FTacMatchFormatTest::RunTest(const FString&)
{
	using namespace TacMatchFormat;
	const UTacMatchRules* Rules = NewObject<UTacMatchRules>();	// 8 rounds per half, first to 9, overtime 2 + 2.

	TestTrue(TEXT("Team one attacks first"), GetAttackers(*Rules, 1) == ETacTeam::One && GetAttackers(*Rules, 8) == ETacTeam::One);
	TestTrue(TEXT("Sides swap for the second half"), GetAttackers(*Rules, 9) == ETacTeam::Two && GetAttackers(*Rules, 16) == ETacTeam::Two);

	TestTrue(TEXT("Half-time after round 8"), Decide(*Rules, 8, 5, 3).Next == ENextStep::SwapSides);
	TestTrue(TEXT("No swap in the middle of a half"), Decide(*Rules, 5, 3, 2).Next == ENextStep::NextRound);

	const FDecision Early = Decide(*Rules, 12, 9, 3);
	TestTrue(TEXT("Match ends as soon as it is decided"), Early.Next == ENextStep::MatchOver && Early.Winner == ETacTeam::One);

	const FDecision Tie = Decide(*Rules, 16, 8, 8);
	TestTrue(TEXT("8-8 goes to overtime"), Tie.Next != ENextStep::MatchOver && Tie.bStartsOvertime);
	TestEqual(TEXT("First overtime is won at 11"), GetRoundsToWin(*Rules, 17), 11);
	TestTrue(TEXT("11-8 wins overtime"), Decide(*Rules, 19, 11, 8).Next == ENextStep::MatchOver);
	TestTrue(TEXT("10-10 starts another block"), Decide(*Rules, 20, 10, 10).bStartsOvertime);
	TestEqual(TEXT("Second overtime is won at 13"), GetRoundsToWin(*Rules, 21), 13);
	TestTrue(TEXT("Sides alternate in overtime"), GetAttackers(*Rules, 17) != GetAttackers(*Rules, 19));

	UTacMatchRules* NoOvertime = NewObject<UTacMatchRules>();
	NoOvertime->OvertimeRoundsPerHalf = 0;
	const FDecision Draw = Decide(*NoOvertime, 16, 8, 8);
	TestTrue(TEXT("Without overtime 8-8 is a draw"), Draw.Next == ENextStep::MatchOver && Draw.Winner == ETacTeam::None);

	// Play out every possible sequence length: the match must always terminate with a legal result.
	for (int32 Seed = 0; Seed < 200; ++Seed)
	{
		FRandomStream Random(Seed);
		int32 Scores[2] = { 0, 0 };
		int32 Round = 0;
		while (Round < 400)
		{
			++Round;
			Scores[Random.RandRange(0, 1)]++;
			if (Decide(*Rules, Round, Scores[0], Scores[1]).Next == ENextStep::MatchOver)
			{
				break;
			}
		}
		if (Round >= 400 || FMath::Abs(Scores[0] - Scores[1]) < 1)
		{
			AddError(FString::Printf(TEXT("Seed %d ended %d-%d after %d rounds"), Seed, Scores[0], Scores[1], Round));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacEconomyTest, "FPSgame.Economy.RoundIncome", TestFlags)
bool FTacEconomyTest::RunTest(const FString&)
{
	const FTacEconomyRules Rules;
	FTacRoundIncomeQuery Query;

	Query.bWon = true;
	Query.Reason = ETacRoundEndReason::DefendersEliminated;
	TestEqual(TEXT("Elimination win"), UTacEconomyComponent::ComputeRoundIncome(Rules, Query), Rules.RoundWinReward);
	Query.Reason = ETacRoundEndReason::BreachCompleted;
	TestEqual(TEXT("Objective win pays a bonus"), UTacEconomyComponent::ComputeRoundIncome(Rules, Query), Rules.RoundWinReward + Rules.BreachWinBonus);

	Query = FTacRoundIncomeQuery();
	int32 Previous = 0;
	for (int32 Losses = 1; Losses <= Rules.LossRewards.Num() + 2; ++Losses)
	{
		Query.ConsecutiveLosses = Losses;
		const int32 Income = UTacEconomyComponent::ComputeRoundIncome(Rules, Query);
		TestTrue(TEXT("Loss income never decreases"), Income >= Previous);
		Previous = Income;
	}
	TestEqual(TEXT("Loss income is capped"), Previous, Rules.LossRewards.Last());
	TestTrue(TEXT("Winning always pays more than losing with the same objective"), Rules.RoundWinReward > Rules.LossRewards[0]);

	Query.ConsecutiveLosses = 1;
	Query.bAttacker = true;
	Query.bCoreWasSeated = true;
	Query.Reason = ETacRoundEndReason::BreachPurged;
	TestEqual(TEXT("Seated Core softens a loss"), UTacEconomyComponent::ComputeRoundIncome(Rules, Query), Rules.LossRewards[0] + Rules.SeatedLossBonus);

	Query = FTacRoundIncomeQuery();
	Query.bAttacker = true;
	Query.bSurvived = true;
	Query.ConsecutiveLosses = 3;
	Query.Reason = ETacRoundEndReason::TimeExpired;
	TestEqual(TEXT("Attackers who sat out the clock earn nothing"), UTacEconomyComponent::ComputeRoundIncome(Rules, Query), 0);
	Query.bSurvived = false;
	TestTrue(TEXT("Those who died trying do"), UTacEconomyComponent::ComputeRoundIncome(Rules, Query) > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacCoreBeepTest, "FPSgame.Objectives.BeepInterval", TestFlags)
bool FTacCoreBeepTest::RunTest(const FString&)
{
	float Previous = ATacBreachCore::GetBeepInterval(40.f, 40.f);
	for (float Remaining = 39.f; Remaining >= 0.f; Remaining -= 1.f)
	{
		const float Interval = ATacBreachCore::GetBeepInterval(Remaining, 40.f);
		TestTrue(TEXT("Beeps accelerate"), Interval <= Previous);
		TestTrue(TEXT("Beeps never overlap into a tone"), Interval >= 0.1f);
		Previous = Interval;
	}
	return true;
}

#endif
