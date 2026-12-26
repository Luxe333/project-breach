#pragma once

#include "Character/TacHealthComponent.h"
#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "GameFramework/Character.h"
#include "Weapons/TacGunMath.h"
#include "TacCharacter.generated.h"

class UCameraComponent;
class UStaticMeshComponent;
class UTacAnimInstance;
class UTacCharacterMovement;
class UTacFootstepComponent;
class UTacHitboxComponent;
class UTacInteractionComponent;
class UTacInventoryComponent;
class UTacMatchRules;
class UTacViewmodelComponent;

/** Replicated description of a death, enough for every client to play the same animation. */
USTRUCT()
struct FTacDeathState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bDead = false;

	/** Where the fatal hit came from relative to the body: 0 front, 1 right, 2 back, 3 left. */
	UPROPERTY()
	uint8 Direction = 0;
};

/** Equipment other players can see on the body. */
UENUM(meta = (Bitflags))
enum class ETacVisibleGear : uint8
{
	None = 0,
	Vest = 1 << 0,
	Helmet = 1 << 1,
	Device = 1 << 2
};

/**
 * Player or bot body.
 *
 * The class itself only wires components together, answers questions about its state and turns player intent into
 * calls on the right component. Behaviour lives in the components.
 */
UCLASS()
class FPSGAME_API ATacCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	explicit ATacCharacter(const FObjectInitializer& ObjectInitializer);

	/** Authority only, before FinishSpawning. */
	void InitializeTeam(ETacTeam InTeam, ETacSide InSide);

	//~ Components
	UTacCharacterMovement* GetTacMovement() const;
	UTacHealthComponent* GetHealth() const { return Health; }
	UTacInventoryComponent* GetInventory() const { return Inventory; }
	UTacInteractionComponent* GetInteraction() const { return Interaction; }
	UTacHitboxComponent* GetHitboxes() const { return Hitboxes; }
	UTacViewmodelComponent* GetViewmodel() const { return Viewmodel; }
	USkeletalMeshComponent* GetArmsMesh() const { return Arms; }
	UCameraComponent* GetCamera() const { return Camera; }

	//~ Player intent. Called by the player controller and by bots.
	void SetCrouchHeld(bool bHeld);
	void SetWalkHeld(bool bHeld);
	void SetSprintHeld(bool bHeld);
	void PressFire();
	void ReleaseFire();
	void PressAltFire();
	void ReleaseAltFire();
	void Inspect();

	//~ State
	ETacTeam GetTeam() const { return Team; }
	ETacSide GetSide() const { return Side; }
	bool IsFriendly(const ATacCharacter* Other) const { return Other && Other->Team == Team; }
	bool IsAlive() const { return !Death.bDead; }

	//~ ACharacter: jump buffering for bunny hops.
	virtual void ClearJumpInput(float DeltaTime) override;
	virtual void StopJumping() override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;
	bool IsSprinting() const;
	bool IsInteracting() const;

	/** Rooted: staging, half-time, using an objective. */
	bool IsMovementLocked() const;

	/** The current match phase permits using weapons. */
	bool IsCombatAllowed() const;

	/** Hands are busy: sprinting (including the recovery) or interacting. Tolerance is the slack granted by the server. */
	bool IsFireBlocked(float Tolerance = 0.f) const;

	/** The local player is looking through this character's eyes, either playing or spectating. */
	bool IsLocallyViewed() const;

	float GetWeaponSpeedScale() const;
	FTacShooterStance GetShooterStance() const;

	/** Eye position. Bullets start here, on the client as well as on the server. */
	FVector GetShotOrigin() const;

	const UTacMatchRules& GetMatchRules() const;

	/** Remaining strength of a flash, 1 = completely blind. Known to the owner and the server. */
	float GetBlindness() const;

	//~ Damage, authority only
	virtual FTacDamageResult ReceiveDamage(const FTacDamageInfo& Info, const FVector& HitPoint);
	void ApplyBlindness(float Strength, float Duration);

	/** Tells bots that this character made a sound. */
	void ReportNoise(float Radius);

	//~ Presentation events raised by weapons and the inventory
	void NotifyWeaponChanged();
	void NotifyWeaponFired();
	void NotifyReload(float Duration);
	void NotifyReloadCancelled();
	void NotifyThrow();
	/** A blade strike landing after WindUp. Variant picks one of the slash clips of the body. */
	void NotifyStrike(bool bThrust, uint8 Variant, float WindUp);

	//~ ACharacter
	virtual void Tick(float DeltaSeconds) override;
	virtual void PostInitializeComponents() override;
	virtual FRotator GetBaseAimRotation() const override;
	virtual FVector GetPawnViewLocation() const override { return GetShotOrigin(); }
	virtual float TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;
	virtual void FellOutOfWorld(const UDamageType& DamageType) override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

	virtual void Die(const FTacDamageInfo& Info);

	/** Back to life in place. Only used by practice targets. */
	void Revive();

private:
	UFUNCTION()
	void OnRep_Identity();

	UFUNCTION()
	void OnRep_Death();

	/** The death clips only cover the first stagger. Physics takes over from there, on every machine for itself. */
	void StartRagdoll();
	void StopRagdoll();

	UFUNCTION()
	void OnRep_VisibleGear();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastHit(FVector_NetQuantize Location, ETacHitRegion Region, uint8 Direction);

	UFUNCTION(Client, Reliable)
	void ClientBlind(float Strength, float Duration);

	void HandleLanded(float FallSpeed);
	void ApplyFaction();
	void UpdateVisibleGear();
	void UpdateEyeHeight(float DeltaSeconds);
	void UpdateCamera(float DeltaSeconds);
	uint8 GetHitDirection(const FVector& Origin) const;
	UTacAnimInstance* GetBodyAnimation() const;
	UTacAnimInstance* GetArmsAnimation() const;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UCameraComponent> Camera;

	/** First-person arms, rendered only for whoever looks through this character. */
	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<USkeletalMeshComponent> Arms;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacHealthComponent> Health;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacInventoryComponent> Inventory;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacInteractionComponent> Interaction;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacHitboxComponent> Hitboxes;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacViewmodelComponent> Viewmodel;

	UPROPERTY(VisibleAnywhere, Category = "Character")
	TObjectPtr<UTacFootstepComponent> Footsteps;

	UPROPERTY(ReplicatedUsing = OnRep_Identity)
	ETacTeam Team = ETacTeam::None;

	UPROPERTY(ReplicatedUsing = OnRep_Identity)
	ETacSide Side = ETacSide::None;

	UPROPERTY(ReplicatedUsing = OnRep_Death)
	FTacDeathState Death;

	FTimerHandle RagdollTimer;

	UPROPERTY(ReplicatedUsing = OnRep_VisibleGear)
	uint8 VisibleGear = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> GearMeshes;

	/** Parallel to GearMeshes. */
	TArray<bool> GearNeedsHelmet;

	/** Eye height above the feet, blended while crouching. */
	float EyeHeight = 164.f;
	double LastEyeZ = 0.0;

	double LastSprintTime = -10.0;
	bool bSprintHeld = false;

	double BlindStart = -100.0;
	float BlindDuration = 0.f;
	float BlindStrength = 0.f;
	float CurrentZoom = 1.f;
};
