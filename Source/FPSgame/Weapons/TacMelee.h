#pragma once

#include "CoreMinimal.h"
#include "Weapons/TacWeapon.h"
#include "TacMelee.generated.h"

class ATacCharacter;
class UTacMeleeDefinition;
struct FTacMeleeAttack;

/** One strike as reported by the owning client when the blade arrives. Like a shot, it says what was done, not what was hit. */
USTRUCT()
struct FTacStrikeRequest
{
	GENERATED_BODY()

	UPROPERTY()
	bool bThrust = false;

	/** Server time of the world state the attacker was looking at. Drives lag compensation. */
	UPROPERTY()
	float ViewTime = 0.f;

	UPROPERTY()
	FVector_NetQuantize10 Origin;

	UPROPERTY()
	uint16 AimPitch = 0;

	UPROPERTY()
	uint16 AimYaw = 0;
};

/** What a strike found. Shared by the server and the cosmetic prediction of the attacker. */
struct FTacStrikeTarget
{
	TWeakObjectPtr<ATacCharacter> Victim;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
	EPhysicalSurface Surface = SurfaceType_Default;
	bool bWorld = false;
	bool bFromBehind = false;
};

/**
 * The knife. Primary fire slashes and repeats while held, alternate fire thrusts. Strikes from behind deal far more.
 *
 * Flow of a strike:
 *   owning client   input -> animation, sound, ServerStrikeStarted -> after the wind-up: ServerStrike
 *   server          validate timing and origin -> rewind hitboxes -> damage -> MulticastStrikeImpact
 *   other clients   animation from MulticastStrikeStarted, impact from MulticastStrikeImpact
 */
UCLASS()
class FPSGAME_API ATacMelee : public ATacWeapon
{
	GENERATED_BODY()

public:
	ATacMelee();

	const UTacMeleeDefinition* GetMelee() const;

	/**
	 * Searches the cone in front of Origin for the closest enemy that no wall hides. RewindTime < 0 uses current poses.
	 * Returns false if neither a body nor a wall was hit.
	 */
	static bool FindTarget(const UWorld& World, const ATacCharacter& Attacker, const UTacMeleeDefinition& Melee, const FTacMeleeAttack& Attack,
		const FVector& Origin, const FRotator& Aim, double RewindTime, FTacStrikeTarget& OutTarget);

	/** The blade travels the way the target faces (within BackAngle): the strike comes from behind. */
	static bool IsFromBehind(const FVector& AttackerLocation, const FVector& VictimLocation, const FVector& VictimFacing, float BackAngle);

	/** Rejected strike requests, for tests and diagnostics. */
	int32 GetRejectedStrikes() const { return RejectedStrikes; }

	//~ ATacWeapon
	virtual void StartFire() override;
	virtual void StopFire() override { bSlashHeld = false; }
	virtual void StartAltFire() override;
	virtual void StopAltFire() override { bThrustHeld = false; }
	virtual void OnUnequipped() override;
	virtual bool CanBeDropped() const override { return false; }

	/** Authority: resolves a strike as if it had been requested now. Used by tests and the host's own input. */
	void AuthorizeStrike(const FTacStrikeRequest& Request, bool bTrusted);

private:
	const FTacMeleeAttack& GetAttack(bool bThrust) const;
	void BeginStrike(bool bThrust);
	void DeliverStrike();
	void ContinueHeld();
	void PlayStrike(bool bThrust, uint8 Variant);
	void PlayImpact(const FTacStrikeTarget& Target);

	UFUNCTION(Server, Unreliable)
	void ServerStrikeStarted(bool bThrust, uint8 Variant);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStrikeStarted(bool bThrust, uint8 Variant);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerStrike(const FTacStrikeRequest& Request);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastStrikeImpact(FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal, uint8 Surface, bool bBody);

	//~ Controlling machine
	FTimerHandle StrikeTimer;
	FTimerHandle RepeatTimer;
	double NextStrikeTime = 0.0;
	bool bStrikePending = false;
	bool bPendingThrust = false;
	bool bSlashHeld = false;
	bool bThrustHeld = false;
	uint8 SlashVariant = 0;

	//~ Server
	double ServerReadyTime = 0.0;
	int32 RejectedStrikes = 0;
};
