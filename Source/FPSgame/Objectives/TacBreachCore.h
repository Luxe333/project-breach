#pragma once

#include "CoreMinimal.h"
#include "Character/TacInteraction.h"
#include "Core/TacTypes.h"
#include "GameFramework/Actor.h"
#include "Weapons/TacWeapon.h"
#include "TacBreachCore.generated.h"

class ATacObjectiveSite;
class UAudioComponent;
class UPointLightComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/** The Core in a player's hands. Using it inside a facility starts seating it. */
UCLASS()
class FPSGAME_API ATacCoreTool : public ATacWeapon
{
	GENERATED_BODY()

public:
	virtual void StartFire() override;
	virtual void StopFire() override;
	virtual bool CanBeDropped() const override { return true; }
};

/**
 * The Breach Core in the world: lying on the ground or seated in a facility. While carried it is an ATacCoreTool in
 * the carrier's inventory instead.
 */
UCLASS()
class FPSGAME_API ATacBreachCore : public AActor, public ITacInteractable
{
	GENERATED_BODY()

public:
	ATacBreachCore();

	//~ Authority
	static ATacBreachCore& DropFrom(ATacCharacter& Character, const FVector& Location, const FVector& Impulse);
	static ATacBreachCore& SeatAt(ATacCharacter& Character, const ATacObjectiveSite& Site);

	ETacCoreState GetState() const { return State; }

	/** Server time at which the breach completes. Only meaningful while seated. */
	float GetDetonationTime() const { return DetonationTime; }

	//~ ITacInteractable: picking up (attackers) or purging (defenders)
	virtual bool CanInteract(const ATacCharacter& Character) const override;
	virtual float GetInteractDuration(const ATacCharacter& Character) const override;
	virtual FText GetInteractPrompt(const ATacCharacter& Character) const override;
	virtual void OnInteractStarted(ATacCharacter& Character) override;
	virtual void OnInteractCancelled(ATacCharacter& Character) override;
	virtual void OnInteractCompleted(ATacCharacter& Character) override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Seconds between beeps for a given remaining time. Accelerates towards the end. Exposed for tests. */
	static float GetBeepInterval(float RemainingTime, float TotalTime);

protected:
	virtual void BeginPlay() override;

private:
	static ATacBreachCore& SpawnCore(UWorld& World, const FVector& Location, float Yaw, ETacCoreState InitialState);

	UFUNCTION()
	void OnRep_State();

	UFUNCTION()
	void OnTouched(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void GiveTo(ATacCharacter& Character);
	void Detonate();
	double GetServerNow() const;

	UFUNCTION(NetMulticast, Reliable)
	void MulticastDetonated();

	UPROPERTY(VisibleAnywhere, Category = "Core")
	TObjectPtr<USphereComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Core")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Core")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Core")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(VisibleAnywhere, Category = "Core")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(ReplicatedUsing = OnRep_State)
	ETacCoreState State = ETacCoreState::Dropped;

	UPROPERTY(Replicated)
	float DetonationTime = 0.f;

	UPROPERTY(Replicated)
	float BreachDuration = 1.f;

	/** Only one defender can purge at a time. */
	UPROPERTY(Replicated)
	TObjectPtr<ATacCharacter> Purger;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> PurgeAudio;

	TWeakObjectPtr<ATacCharacter> DroppedBy;
	double DropTime = 0.0;
	double NextBeepTime = 0.0;
};
