#pragma once

#include "CoreMinimal.h"
#include "AI/TacTeamMemory.h"
#include "Components/ActorComponent.h"
#include "Core/TacTypes.h"
#include "GameFramework/Actor.h"
#include "TacBotManager.generated.h"

class ATacBotController;
class ATacCharacter;
class ATacGameMode;
class ATacObjectiveSite;
class ATacPlayerState;
class UArrowComponent;

UENUM(BlueprintType)
enum class ETacPointRole : uint8
{
	/** Position from which a defender watches an approach. The arrow is the direction to watch. */
	Hold,
	/** Waypoint of an attack lane. Picking different ones spreads attackers over the map. */
	Route,
	/** Position from which attackers protect a seated Core. */
	Guard,
	/** Where smoke helps attackers to enter the site. */
	SmokeTarget,
	/** Narrow passage towards a site. Defenders deny it with utility. */
	Choke
};

/** Designer-placed hint for bots. The navigation mesh answers "how", these points answer "where". */
UCLASS()
class FPSGAME_API ATacTacticalPoint : public AActor
{
	GENERATED_BODY()

public:
	ATacTacticalPoint();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bot")
	ETacPointRole PointRole = ETacPointRole::Hold;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bot")
	FName SiteId = TEXT("C");

private:
	UPROPERTY(VisibleAnywhere, Category = "Bot")
	TObjectPtr<UArrowComponent> Arrow;
};

/** Human-like limits of a bot. */
USTRUCT(BlueprintType)
struct FTacBotSkill
{
	GENERATED_BODY()

	/** Seconds between seeing an enemy and acting on it. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float ReactionTime = 0.38f;

	/** Maximum turn rate while aiming, degrees per second. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float AimSpeed = 260.f;

	/** Aim error in degrees when a target is first engaged. Shrinks while tracking it. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float AimError = 3.2f;

	/** Share of engagements aimed at the head. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float HeadshotChance = 0.25f;

	/** Share of recoil the bot compensates. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float RecoilControl = 0.6f;

	/** Factor on reaction time and aim error of a bot that was already holding the angle its target walked into. */
	UPROPERTY(EditAnywhere, Category = "Bot")
	float HeldAngleFactor = 0.6f;
};

/** Fills teams with bots and coordinates them: round plan, noise, shared sightings. Server only. */
UCLASS()
class FPSGAME_API UTacBotManager : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacBotManager();

	/** Players per team that bots fill up to. 0 = no bots. */
	void SetFillTarget(int32 PerTeam) { FillTarget = FMath::Max(0, PerTeam); }
	void SetSkillLevel(int32 Level);
	const FTacBotSkill& GetSkill() const { return Skill; }

	/** Adds or removes bots until every team has the right size. Humans always take precedence. */
	void BalanceTeams();

	//~ Round events
	void OnRoundPrepared();
	void OnRoundLive();
	void OnCoreSeated(FName SiteId);
	void OnCharacterKilled(const ATacCharacter& Victim, const ATacPlayerState* Killer);

	/** Something audible happened. Bots of the other team within Radius will look into it. */
	void ReportNoise(const ATacCharacter& Source, float Radius);

	/** A bot has an enemy in view. Called for as long as it does, and only for what the bot really sees. */
	void NoteContact(ETacTeam SeenBy, const ATacCharacter& Enemy);
	/** A bot engages a new enemy: share it with the team, as players would over voice. */
	void ReportSighting(ETacTeam SpottedBy, const ATacCharacter& Enemy);

	//~ Shared plan
	ATacObjectiveSite* GetAttackTarget() const { return AttackTarget.Get(); }
	const TArray<TObjectPtr<ATacObjectiveSite>>& GetSites() const { return Sites; }

	/** Unclaimed point of a role near a site. Null if the map has none. */
	ATacTacticalPoint* ClaimPoint(ETacPointRole Role, FName SiteId, const ATacBotController& ClaimedBy);
	ATacTacticalPoint* FindRandomPoint(ETacPointRole Role, FName SiteId) const;
	/** Closest point of a role within MaxDistance of a location. Null if there is none. */
	const ATacTacticalPoint* FindNearestPoint(ETacPointRole Role, FName SiteId, const FVector& Location, double MaxDistance) const;

	TArray<ATacBotController*> GetBots(ETacTeam Team) const;

private:
	ATacGameMode* GetGameMode() const;
	void AddBot(ETacTeam Team);
	bool RemoveBot(ETacTeam Team);
	void CacheMap();
	void PlanLurkers(const TArray<ATacBotController*>& Attackers);
	/** Defenders shift towards a site where the team knows of several attackers. */
	void ConsiderRotations(ETacTeam Defenders, const FVector& AttackerLocation);

	UPROPERTY(Transient)
	TArray<TObjectPtr<ATacBotController>> Bots;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ATacObjectiveSite>> Sites;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ATacTacticalPoint>> Points;

	TMap<TWeakObjectPtr<ATacTacticalPoint>, TWeakObjectPtr<const ATacBotController>> Claims;
	TWeakObjectPtr<ATacObjectiveSite> AttackTarget;
	/** What each team has seen of the other one this round. */
	TMap<ETacTeam, FTacTeamMemory> Memories;
	FTacBotSkill Skill;
	int32 FillTarget = 0;
	int32 NextName = 0;
	bool bMapCached = false;
};
