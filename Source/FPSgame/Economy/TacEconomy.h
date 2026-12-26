#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TacTypes.h"
#include "GameFramework/Actor.h"
#include "TacEconomy.generated.h"

class ATacCharacter;
class ATacGameMode;
class ATacPlayerState;
class UBoxComponent;
class UTacItemDefinition;
struct FTacEconomyRules;

/** Area in which one side may purchase. */
UCLASS()
class FPSGAME_API ATacBuyZone : public AActor
{
	GENERATED_BODY()

public:
	ATacBuyZone();

	bool Contains(const FVector& Location) const;
	static bool IsInZoneOf(const UWorld* World, const FVector& Location, ETacSide Side);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy")
	ETacSide Side = ETacSide::Attack;

private:
	UPROPERTY(VisibleAnywhere, Category = "Economy")
	TObjectPtr<UBoxComponent> Zone;
};

/** What a team earns for a round. Plain data in, plain number out: the formula is covered by unit tests. */
struct FTacRoundIncomeQuery
{
	bool bWon = false;
	bool bSurvived = false;
	bool bAttacker = false;
	bool bCoreWasSeated = false;
	int32 ConsecutiveLosses = 0;
	ETacRoundEndReason Reason = ETacRoundEndReason::None;
};

/** One purchase of the current buy period, kept so it can be returned for a full refund. */
USTRUCT()
struct FTacPurchaseRecord
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UTacItemDefinition> Item;

	UPROPERTY()
	TWeakObjectPtr<ATacPlayerState> Buyer;

	/** Armour before the purchase, restored by the refund. */
	float PreviousArmor = 0.f;
	bool bPreviousHelmet = false;
};

/** All money flow. Lives on the game mode, so it only ever exists on the server. */
UCLASS()
class FPSGAME_API UTacEconomyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	//~ Rules shared with the buy menu. Client and server call the same function, the server has the last word.
	static ETacPurchaseResult CheckPurchase(const ATacPlayerState* Buyer, const UTacItemDefinition* Item);
	static FText DescribeResult(ETacPurchaseResult Result);
	static int32 ComputeRoundIncome(const FTacEconomyRules& Rules, const FTacRoundIncomeQuery& Query);

	//~ Authority
	ETacPurchaseResult Purchase(ATacPlayerState& Buyer, const UTacItemDefinition* Item);
	bool Refund(ATacPlayerState& Buyer, const UTacItemDefinition* Item);

	/** Everybody starts over: match start, half-time, overtime. */
	void ResetFunds(int32 Amount);
	void GrantFunds(ATacPlayerState& Player, int32 Amount);

	void AwardElimination(ATacPlayerState& Killer, const UTacItemDefinition* Item);
	void AwardAssist(ATacPlayerState& Player);
	void AwardObjective(ATacPlayerState& Player, int32 Amount);
	void PenalizeTeamKill(ATacPlayerState& Killer);
	void PayRoundIncome(ETacTeam Winner, ETacRoundEndReason Reason, bool bCoreWasSeated);

	/** New round: clears refunds and the per-round income report. */
	void BeginRound();
	void CloseBuyPeriod() { Records.Reset(); }

	int32 GetConsecutiveLosses(ETacTeam Team) const { return Losses[Tac::TeamIndex(Team)]; }

private:
	const FTacEconomyRules& GetRules() const;
	ATacGameMode* GetGameMode() const;

	UPROPERTY(Transient)
	TArray<FTacPurchaseRecord> Records;

	int32 Losses[2] = { 0, 0 };
};
