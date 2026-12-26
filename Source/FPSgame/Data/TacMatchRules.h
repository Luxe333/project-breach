#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/TacTypes.h"
#include "TacMatchRules.generated.h"

/** Every amount of money in the game. Currency is "scrip". */
USTRUCT(BlueprintType)
struct FTacEconomyRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funds")
	int32 StartingFunds = 900;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funds")
	int32 MaxFunds = 15000;

	/** Funds given to everybody at the start of overtime. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Funds")
	int32 OvertimeFunds = 9000;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	int32 RoundWinReward = 3100;

	/** Extra for the attackers when the round is won by completing the breach. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	int32 BreachWinBonus = 350;

	/** Extra for the defenders when the round is won by purging the Core. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	int32 PurgeWinBonus = 350;

	/** Loss income by consecutive losses. The last entry repeats. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	TArray<int32> LossRewards = { 1500, 1950, 2400, 2850, 3200 };

	/** Paid to every attacker when the Core was seated but the round was still lost. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	int32 SeatedLossBonus = 700;

	/** Survivors of a round lost on time get no loss income: hiding is not a strategy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Round")
	bool bNoIncomeForTimeoutSurvivors = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	int32 SeatCoreReward = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	int32 PurgeCoreReward = 300;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	int32 AssistReward = 100;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player")
	int32 TeamKillPenalty = 600;

	/** Total utility items a player may carry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Restrictions")
	int32 MaxUtility = 4;

	int32 GetLossReward(int32 ConsecutiveLosses) const
	{
		return LossRewards.Num() ? LossRewards[FMath::Clamp(ConsecutiveLosses - 1, 0, LossRewards.Num() - 1)] : 0;
	}
};

/** Complete rule set of a match. Game modes pick one, so formats can be added without code. */
UCLASS(BlueprintType)
class FPSGAME_API UTacMatchRules : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = "1", ClampMax = "8"))
	int32 PlayersPerTeam = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = "1"))
	int32 RoundsPerHalf = 8;

	/** Rounds needed to win in regulation. Must exceed RoundsPerHalf so that both sides are played. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = "1"))
	int32 RoundsToWin = 9;

	/** Overtime is played in blocks; sides swap in the middle of a block. 0 = a tied match is a draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Format", meta = (ClampMin = "0"))
	int32 OvertimeRoundsPerHalf = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float WarmupTime = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float StagingTime = 14.f;

	/** Purchases stay open this long after the round goes live. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float LateBuyTime = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float RoundTime = 105.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float DebriefTime = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float HalftimeTime = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Timing", meta = (Units = "s"))
	float MatchOverTime = 18.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Units = "s"))
	float SeatTime = 3.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Units = "s"))
	float BreachTime = 42.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Units = "s"))
	float PurgeTime = 9.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Units = "s"))
	float PurgeTimeWithKit = 4.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective", meta = (Units = "cm"))
	float BreachBlastRadius = 1700.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	float BreachBlastDamage = 420.f;

	/** Damage scale for hits on team-mates. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat", meta = (ClampMin = "0", ClampMax = "1"))
	float FriendlyFireScale = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy")
	FTacEconomyRules Economy;
};
