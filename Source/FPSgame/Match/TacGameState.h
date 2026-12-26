#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "GameFramework/GameStateBase.h"
#include "TacGameState.generated.h"

class ATacPlayerState;
class UTacItemDefinition;
class UTacMatchRules;

/** Public knowledge about the objective. Who carries the Core is deliberately not part of it. */
USTRUCT(BlueprintType)
struct FTacCoreStatus
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	ETacCoreState State = ETacCoreState::Inactive;

	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	FName SiteId;

	/** Server time. */
	UPROPERTY(BlueprintReadOnly, Category = "Objective")
	float DetonationTime = 0.f;
};

USTRUCT(BlueprintType)
struct FTacRoundResult
{
	GENERATED_BODY()

	/** 0 = no round finished yet. */
	UPROPERTY(BlueprintReadOnly, Category = "Round")
	int32 RoundNumber = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Round")
	ETacTeam WinningTeam = ETacTeam::None;

	UPROPERTY(BlueprintReadOnly, Category = "Round")
	ETacSide WinningSide = ETacSide::None;

	UPROPERTY(BlueprintReadOnly, Category = "Round")
	ETacRoundEndReason Reason = ETacRoundEndReason::None;

	/** Most valuable player of the round. */
	UPROPERTY(BlueprintReadOnly, Category = "Round")
	TObjectPtr<ATacPlayerState> Standout;

	UPROPERTY(BlueprintReadOnly, Category = "Round")
	bool bStandoutForObjective = false;
};

USTRUCT(BlueprintType)
struct FTacKillEvent
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	TObjectPtr<ATacPlayerState> Killer;

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	TObjectPtr<ATacPlayerState> Assister;

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	TObjectPtr<ATacPlayerState> Victim;

	/** Null for falls and the Breach Core. */
	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	TObjectPtr<const UTacItemDefinition> Item;

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	bool bHeadshot = false;

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	bool bThroughWall = false;

	UPROPERTY(BlueprintReadOnly, Category = "Kill")
	bool bThroughSmoke = false;
};

DECLARE_MULTICAST_DELEGATE_OneParam(FTacPhaseChangedSignature, ETacMatchPhase);
DECLARE_MULTICAST_DELEGATE_OneParam(FTacRoundResultSignature, const FTacRoundResult&);
DECLARE_MULTICAST_DELEGATE_OneParam(FTacKillSignature, const FTacKillEvent&);

/** Match state every player may know. Written by ATacGameMode only. */
UCLASS()
class FPSGAME_API ATacGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	ATacGameState();

	//~ Queries
	ETacMatchPhase GetPhase() const { return Phase; }
	float GetPhaseTimeRemaining() const;
	float GetPhaseTimeElapsed() const;
	int32 GetRoundNumber() const { return RoundNumber; }
	int32 GetScore(ETacTeam Team) const;
	ETacTeam GetAttackingTeam() const { return AttackingTeam; }
	ETacSide GetSideOf(ETacTeam Team) const;
	ETacTeam GetTeamOnSide(ETacSide Side) const;
	const UTacMatchRules& GetRules() const;
	const FTacCoreStatus& GetCoreStatus() const { return Core; }
	const FTacRoundResult& GetLastResult() const { return LastResult; }
	const TArray<FTacRoundResult>& GetHistory() const { return History; }
	ETacTeam GetMatchWinner() const { return MatchWinner; }
	bool IsPractice() const { return bPractice; }

	/** Purchases possible right now, ignoring location and funds. */
	bool IsBuyPeriod() const;
	float GetBuyTimeRemaining() const;

	/** Players of a team, best score first. */
	TArray<ATacPlayerState*> GetTeamPlayers(ETacTeam Team) const;

	//~ Authority
	void SetRules(const UTacMatchRules* InRules) { Rules = InRules; }
	void SetPractice(bool bInPractice) { bPractice = bInPractice; }
	void SetPhase(ETacMatchPhase NewPhase, float Duration);
	void SetRound(int32 InRoundNumber, ETacTeam InAttackingTeam);
	void SetScore(ETacTeam Team, int32 Score);
	void SetCoreStatus(const FTacCoreStatus& Status);
	void SetRoundResult(const FTacRoundResult& Result);
	void SetMatchWinner(ETacTeam Winner) { MatchWinner = Winner; }
	void ResetMatch();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastKill(const FTacKillEvent& Event);

	//~ Raised on server and clients
	FTacPhaseChangedSignature OnPhaseChanged;
	FTacRoundResultSignature OnRoundResult;
	FTacKillSignature OnKill;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Phase();

	UFUNCTION()
	void OnRep_LastResult();

	UPROPERTY(Replicated)
	TObjectPtr<const UTacMatchRules> Rules;

	UPROPERTY(ReplicatedUsing = OnRep_Phase)
	ETacMatchPhase Phase = ETacMatchPhase::WaitingForPlayers;

	UPROPERTY(Replicated)
	float PhaseStartTime = 0.f;

	/** Equal to the start time when the phase has no limit. */
	UPROPERTY(Replicated)
	float PhaseEndTime = 0.f;

	UPROPERTY(Replicated)
	int32 RoundNumber = 0;

	UPROPERTY(Replicated)
	ETacTeam AttackingTeam = ETacTeam::One;

	UPROPERTY(Replicated)
	int32 ScoreOne = 0;

	UPROPERTY(Replicated)
	int32 ScoreTwo = 0;

	UPROPERTY(Replicated)
	ETacTeam MatchWinner = ETacTeam::None;

	UPROPERTY(Replicated)
	bool bPractice = false;

	UPROPERTY(Replicated)
	FTacCoreStatus Core;

	UPROPERTY(ReplicatedUsing = OnRep_LastResult)
	FTacRoundResult LastResult;

	/** Finished rounds in order, for the timeline on the scoreboard. */
	UPROPERTY(Replicated)
	TArray<FTacRoundResult> History;
};
