#pragma once

#include "CoreMinimal.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacTypes.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameplayTagContainer.h"
#include "TacGameMode.generated.h"

class ATacCharacter;
class ATacGameState;
class ATacPlayerState;
class UTacBotManager;
class UTacEconomyComponent;
class UTacMatchRules;
class UTacObjectiveRules;
struct FTacDamageInfo;
struct FTacRoundOutcome;

/** Spawn position reserved for one side. */
UCLASS()
class FPSGAME_API ATacTeamStart : public APlayerStart
{
	GENERATED_BODY()

public:
	ATacTeamStart(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	ETacSide Side = ETacSide::Attack;
};

/**
 * Server-side match flow: joining, teams, phases, rounds, half-time, overtime.
 *
 * What a round is about is delegated to UTacObjectiveRules, money to UTacEconomyComponent, bots to UTacBotManager and
 * the format arithmetic to TacMatchFormat. This class only sequences them.
 *
 * URL options:
 *   ?Bots=N			fill every team up to N players with bots (default: full teams)
 *   ?BotSkill=N			0 easy, 1 normal, 2 hard
 *   ?Rules=Name			asset in /Game/Tac/Data/Rules
 *   ?Password=xyz		private lobby
 *   ?Record=1			record a replay of every match
 *   ?AutoStart=1		start without waiting for a human (soak tests, demo servers)
 *   ?TimeScale=X		run the phase clocks X times faster (tests)
 */
UCLASS()
class FPSGAME_API ATacGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ATacGameMode();

	ATacGameState* GetTacGameState() const;
	const UTacMatchRules& GetRules() const;
	UTacObjectiveRules* GetObjectiveRules() const { return ObjectiveRules; }
	UTacEconomyComponent* GetEconomy() const { return Economy; }
	UTacBotManager* GetBots() const { return Bots; }

	//~ Events from gameplay
	/** Damage scale for this pair, or 0 if it must not be applied at all. */
	virtual float GetDamageScale(const ATacCharacter& Victim, const FTacDamageInfo& Info) const;
	virtual void OnCharacterKilled(ATacCharacter& Victim, const FTacDamageInfo& Info);
	void OnObjectiveSeated(ATacCharacter& Character);
	void OnObjectivePurged(ATacCharacter& Character);

	/** Re-checks the win conditions. Call after anything that could decide the round. */
	void EvaluateRound();

	//~ Teams
	bool RequestTeam(AController& Controller, ETacTeam Team);
	int32 CountPlayers(ETacTeam Team, bool bHumansOnly) const;
	/** Team a new participant should join. */
	ETacTeam ChooseTeam(bool bForHuman) const;

	void SpawnPlayer(AController& Controller, const FTacLoadout* Loadout);

	//~ Announcements
	void AnnounceToAll(const FGameplayTag& Cue);
	void AnnounceToSide(ETacSide Side, const FGameplayTag& Cue);

	/** Starts over from warm-up with the same players. */
	void RestartMatch();

	//~ AGameModeBase
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void Logout(AController* Exiting) override;

	/** Every name passes through here: joining, renaming, host and guests alike. Makes it printable and unique. */
	virtual void ChangeName(AController* Controller, const FString& NewName, bool bNameChange) override;
	virtual bool ShouldSpawnAtStartSpot(AController* Player) override { return false; }
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

protected:
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override;
	/** Clients choose their HUD themselves, see ATacPlayerController::BeginPlay. */
	virtual void InitializeHUDForPlayer_Implementation(APlayerController* NewPlayer) override {}

	/** Phases after which a dead player comes straight back (warm-up, practice). */
	virtual bool AllowsRespawn() const;

	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	TSubclassOf<UTacObjectiveRules> ObjectiveRulesClass;

	/** Null = project default. */
	UPROPERTY(EditDefaultsOnly, Category = "Rules")
	TObjectPtr<const UTacMatchRules> RulesOverride;

	UPROPERTY(EditDefaultsOnly, Category = "Classes")
	TSubclassOf<ATacCharacter> CharacterClass;

	void EnterPhase(ETacMatchPhase Phase, float Duration);

private:
	//~ Match flow
	void TryLeaveWaiting();
	void StartMatch();
	void PrepareRound();
	void GoLive();
	void EndRound(const FTacRoundOutcome& Outcome);
	void FinishDebrief();
	void FinishMatch(ETacTeam Winner);
	void OnPhaseExpired();

	void CleanupWorld();
	void RespawnDuringWarmup(TWeakObjectPtr<AController> Controller);
	/** Coins for the players' lockers, sent to each of them. */
	void AwardRoundCoins() const;
	void UpdateStandout(struct FTacRoundResult& Result) const;
	AActor* TakeStart(ETacSide Side);
	void WriteMatchReport() const;
	void StartRecording();
	void StopRecording();

	UPROPERTY(VisibleAnywhere, Category = "Rules")
	TObjectPtr<UTacEconomyComponent> Economy;

	UPROPERTY(VisibleAnywhere, Category = "Rules")
	TObjectPtr<UTacBotManager> Bots;

	UPROPERTY(Transient)
	TObjectPtr<UTacObjectiveRules> ObjectiveRules;

	UPROPERTY(Transient)
	TObjectPtr<const UTacMatchRules> Rules;

	/** Start points not yet used this round. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<ATacTeamStart>> FreeStarts;

	/** Equipment carried over by survivors. */
	TMap<TWeakObjectPtr<AController>, FTacLoadout> Survivors;

	TWeakObjectPtr<ATacPlayerState> ObjectiveHero;

	FString Password;
	bool bAutoStart = false;
	bool bRecord = false;
	bool bRecording = false;
	float TimeScale = 1.f;
	double PhaseDeadline = 0.0;
	bool bPhaseTimed = false;
	bool bRoundTimeExpired = false;
};

/** Free practice: no rounds, everything is free, dummies and bots respawn. */
UCLASS()
class FPSGAME_API ATacPracticeMode : public ATacGameMode
{
	GENERATED_BODY()

public:
	virtual void InitGameState() override;
	virtual void StartPlay() override;

protected:
	virtual bool AllowsRespawn() const override { return true; }
};
