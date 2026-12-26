#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TacThrownProjectile.generated.h"

class ATacCharacter;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;
class UTacFirearmDefinition;
class UTacThrowableDefinition;

/**
 * Base of all thrown utility. The server simulates flight, fuse and activation; clients follow the replicated
 * movement and play effects when told to.
 */
UCLASS(Abstract)
class FPSGAME_API ATacThrownProjectile : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float CollisionRadius = 5.f;

	ATacThrownProjectile();

	/** Authority only. */
	static ATacThrownProjectile* Launch(ATacCharacter& Thrower, const UTacThrowableDefinition& InDefinition, const FVector& Location, const FVector& Velocity);

	const UTacThrowableDefinition* GetDefinition() const { return Definition; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** Fuse ran out. Default: Activate(). */
	virtual void OnFuseExpired() { Activate(); }

	/** Server: the projectile touched something. */
	virtual void OnImpact(const FHitResult& Hit) {}

	/** Server: do what this utility does. Called once. */
	virtual void ApplyEffect() {}

	/** Clients: show what this utility did. */
	virtual void PlayActivationEffects(const FVector& Location);

	/** Server: applies the effect, tells clients and removes the projectile after Linger seconds. */
	void Activate(float Linger = 0.4f);

	AController* GetThrowerController() const;
	ATacCharacter* GetThrower() const;

	/** 0..1 share of a character that a point can see. */
	float GetExposure(const FVector& From, const ATacCharacter& Character) const;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastActivated(FVector_NetQuantize Location);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	TObjectPtr<const UTacThrowableDefinition> Definition;

	bool bActivated = false;

private:
	UFUNCTION()
	void OnRep_Definition();

	UFUNCTION()
	void HandleBounce(const FHitResult& Hit, const FVector& ImpactVelocity);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastBounce(FVector_NetQuantize Location);

	void HandleFuse() { OnFuseExpired(); }

	FTimerHandle FuseTimer;
	double LastBounceTime = 0.0;
};

/** RIVET: fragmentation charge. Blast damage that respects cover, and it opens holes in smoke. */
UCLASS()
class FPSGAME_API ATacFragProjectile : public ATacThrownProjectile
{
	GENERATED_BODY()

protected:
	virtual void ApplyEffect() override;
};

/** FOGBANK: releases a smoke volume once it has come to rest. */
UCLASS()
class FPSGAME_API ATacSmokeProjectile : public ATacThrownProjectile
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void OnFuseExpired() override;
	virtual void ApplyEffect() override;

private:
	bool bFuseDone = false;
	float WaitTime = 0.f;
};

/** ARCFLASH: blinds everybody who sees it go off, in proportion to how directly they were looking. */
UCLASS()
class FPSGAME_API ATacFlashProjectile : public ATacThrownProjectile
{
	GENERATED_BODY()

public:
	/** Blind strength 0..1 from geometry alone. Static and pure so it can be unit tested. */
	static float ComputeBlindness(const FVector& EyeLocation, const FVector& LookDirection, const FVector& FlashLocation, float Radius);

protected:
	virtual void ApplyEffect() override;
};

/** SLAG: bursts on the first floor it touches and leaves a burning area. */
UCLASS()
class FPSGAME_API ATacIncendiaryProjectile : public ATacThrownProjectile
{
	GENERATED_BODY()

protected:
	virtual void OnImpact(const FHitResult& Hit) override;
	virtual void OnFuseExpired() override;
	virtual void ApplyEffect() override;

private:
	FVector BurstLocation = FVector::ZeroVector;
	bool bHasSurface = false;
};

/** ECHO BUOY: plays back the thrower's own weapon for a while. */
UCLASS()
class FPSGAME_API ATacDecoyProjectile : public ATacThrownProjectile
{
	GENERATED_BODY()

protected:
	virtual void OnFuseExpired() override;

private:
	void EmitBurst();

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastFakeShot(const UTacFirearmDefinition* Firearm);

	UPROPERTY(Transient)
	TObjectPtr<const UTacFirearmDefinition> MimickedWeapon;

	FTimerHandle EmitTimer;
	double EndTime = 0.0;
	int32 ShotsLeftInBurst = 0;
};
