#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "Cosmetics/TacCosmetics.h"
#include "GameFramework/PlayerState.h"
#include "TacPlayerState.generated.h"

class ATacCharacter;
class UTacWeaponDefinition;

/** Where this round's money came from. Shown on the end-of-round screen. */
USTRUCT(BlueprintType)
struct FTacIncome
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int32 RoundReward = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int32 CombatReward = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int32 ObjectiveReward = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int32 Spent = 0;

	int32 GetNet() const { return RoundReward + CombatReward + ObjectiveReward - Spent; }
};

/** Statistics of one match. */
USTRUCT(BlueprintType)
struct FTacCombatStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Deaths = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Assists = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 HeadshotKills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Damage = 0;

	/** Cores seated, purged. */
	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Objectives = 0;

	/** Rounds in which this player was the standout. */
	UPROPERTY(BlueprintReadOnly, Category = "Stats")
	int32 Standouts = 0;
};

/** Per-player match data. Funds replicate to the owner only; team-mates get them through UTacTeamViewComponent. */
UCLASS()
class FPSGAME_API ATacPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	ATacPlayerState();

	ETacTeam GetTeam() const { return Team; }
	ETacSide GetSide() const;
	bool IsAliveInRound() const { return bAliveInRound; }
	const FTacCombatStats& GetStats() const { return Stats; }
	int32 GetCombatScore() const;

	/** Owner, server and (through the team view) team-mates only. */
	int32 GetFunds() const { return Funds; }
	const FTacIncome& GetIncome() const { return Income; }

	ATacCharacter* GetTacCharacter() const;

	//~ Authority
	void SetTeam(ETacTeam InTeam);
	void SetAliveInRound(bool bAlive);
	void SetFunds(int32 InFunds);
	FTacCombatStats& EditStats() { return Stats; }
	FTacIncome& EditIncome() { return Income; }
	void ResetMatchStats();

	/** Round-scoped counters, server only. */
	int32 RoundKills = 0;
	float RoundDamage = 0.f;
	/** Spawned for the current round at its start, so the round's coins are earned. */
	bool bPlayedRound = false;

	//~ Weapon finishes. Authority only; weapons carry their finish to everybody else.
	/** Keeps the valid entries: known item, known finish, finish fits the item. Re-dresses the current weapons. */
	void SetCosmetics(const TArray<FTacSkinChoice>& Choices);
	/** For bots: each weapon gets a random finish with the given chance. */
	void RandomizeCosmetics(FRandomStream& Random, float Chance);
	uint16 GetSkinFor(const UTacWeaponDefinition* Weapon) const;
	const TArray<FTacSkinChoice>& GetCosmetics() const { return Cosmetics; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void CopyProperties(APlayerState* PlayerState) override;

private:
	UPROPERTY(Replicated)
	ETacTeam Team = ETacTeam::None;

	UPROPERTY(Replicated)
	bool bAliveInRound = false;

	UPROPERTY(Replicated)
	FTacCombatStats Stats;

	UPROPERTY(Replicated)
	int32 Funds = 0;

	UPROPERTY(Replicated)
	FTacIncome Income;

	TArray<FTacSkinChoice> Cosmetics;
};
