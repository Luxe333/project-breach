#pragma once

#include "AIController.h"
#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "TacBotController.generated.h"

class ATacBreachCore;
class ATacCharacter;
class ATacFirearm;
class ATacObjectiveSite;
class ATacTacticalPoint;
class ATacThrownProjectile;
class UTacBotManager;
class UTacItemDefinition;
class UTacThrowableDefinition;
enum class ETacGearType : uint8;

/**
 * Server-side bot.
 *
 * It plays through the same public interface as a human: it moves with the character's movement component, presses the
 * same weapon triggers, buys through the economy component and uses the same interactions. It only knows what it has
 * seen (field of view, line of sight, smoke, blindness) or heard.
 */
UCLASS()
class FPSGAME_API ATacBotController : public AAIController
{
	GENERATED_BODY()

public:
	ATacBotController();

	//~ Orders from the manager
	void SetAssignedSite(ATacObjectiveSite* Site);
	void Lurk(ATacObjectiveSite& Site, float UntilTimeRemaining);
	void OnRoundPrepared();
	void OnRoundLive();
	void OnCoreSeated();
	void HearNoise(const FVector& Location, bool bFromTeam);
	/** Asked to help at another site. A share of the bots stays, so a fake cannot empty a site completely. */
	void ConsiderRotation(ATacObjectiveSite& Site);

	void Blind(float Duration);
	bool IsDeployed() const;

	//~ AController
	virtual void Tick(float DeltaSeconds) override;
	virtual void UpdateControlRotation(float DeltaTime, bool bUpdatePawn = true) override;
	virtual void OnPossess(APawn* InPawn) override;

private:
	enum class ETask : uint8
	{
		Idle,
		Travel,			// Moving to Destination.
		Hold,			// At the destination, watching.
		SeatCore,
		PurgeCore
	};

	ATacCharacter* GetBotCharacter() const;
	UTacBotManager* GetManager() const;
	double GetNow() const;

	//~ Senses
	void UpdateSenses();
	bool CanSee(const ATacCharacter& Other) const;
	bool HasTarget() const;
	bool ShouldFaceNoise() const;

	//~ Decisions
	void Think();
	void ThinkAttack();
	void ThinkDefense();
	void TravelTo(const FVector& Location, float AcceptRadius = 70.f);
	void HoldAt(const ATacTacticalPoint* Point);
	void UpdateGait();
	void UnstickIfNeeded();
	ATacBreachCore* FindCore() const;
	bool IsClosestTeammateTo(const FVector& Location) const;

	//~ Combat
	void UpdateCombat(float DeltaSeconds);
	void SelectWeapon();
	void ReleaseTrigger();
	bool IsLineOfFireClear(const FVector& Target) const;
	FVector GetAimPoint(const ATacCharacter& Target) const;

	//~ Utility and economy
	void BuyEquipment();
	bool TryBuy(const UTacItemDefinition* Item);
	/** Buys a random firearm of these categories within the budget. Dearer ones are picked more often. */
	bool BuyFirearm(std::initializer_list<ETacItemCategory> Categories, int32 Budget);
	bool BuyGear(ETacGearType Type);
	bool BuyUtility(TSubclassOf<ATacThrownProjectile> Type);
	/** Starts a throw. False, and nothing is used up, if the bot has no such item, cannot reach the spot or would hurt its team. */
	bool ThrowAt(TSubclassOf<ATacThrownProjectile> Type, const FVector& Location);
	/** Opens the assigned site for the team with whatever the bot carries. */
	bool ThrowOnSite();
	/** Stops attackers at a spot, given at body height. */
	bool ThrowToDeny(const FVector& Spot);
	bool IsThrowDistance(const FVector& Spot) const;
	bool IsTeammateNear(const FVector& Spot, double Radius) const;
	void UpdateThrow();

	TWeakObjectPtr<ATacObjectiveSite> AssignedSite;
	TWeakObjectPtr<ATacTacticalPoint> HoldPoint;
	TWeakObjectPtr<ATacTacticalPoint> RoutePoint;
	bool bRouteDone = false;

	/** A lurker keeps the defenders of the other site busy until the round clock falls below this. 0 = not lurking. */
	float LurkUntil = 0.f;

	ETask Task = ETask::Idle;
	FVector Destination = FVector::ZeroVector;
	float DestinationRadius = 70.f;

	//~ Target memory
	TWeakObjectPtr<ATacCharacter> Target;
	double TargetFirstSeen = 0.0;
	double TargetLastSeen = -100.0;
	FVector TargetLastLocation = FVector::ZeroVector;
	bool bTargetVisible = false;
	bool bAimForHead = false;
	/** The target came into an angle this bot was watching. */
	bool bHeldAngle = false;

	//~ Aim
	FRotator AimRotation = FRotator::ZeroRotator;
	FVector2D AimErrorDirection = FVector2D::ZeroVector;
	FVector LookPoint = FVector::ZeroVector;
	bool bHasLookPoint = false;
	double NextGlance = 0.0;
	float GlanceYaw = 0.f;

	//~ Trigger discipline
	bool bTriggerDown = false;
	int32 BurstLeft = 0;
	double NextBurstTime = 0.0;
	uint32 LastShotCounter = 0;
	double TriggerTime = 0.0;
	double StrafeUntil = 0.0;
	float StrafeDirection = 0.f;

	//~ Throwing
	TWeakObjectPtr<class ATacThrowable> ThrowItem;
	FRotator ThrowAim = FRotator::ZeroRotator;
	double ThrowTime = 0.0;
	/** Earliest moment for another throw. Leaves time to put the weapon back up in between. */
	double NextUtilityTime = 0.0;

	double BlindUntil = 0.0;
	double NextThink = 0.0;
	double NextSense = 0.0;
	double AlertUntil = 0.0;
	double LastProgressTime = 0.0;
	FVector LastProgressLocation = FVector::ZeroVector;
};
