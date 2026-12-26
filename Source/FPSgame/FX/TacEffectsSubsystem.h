#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "TacEffectsSubsystem.generated.h"

class UDecalComponent;
class UMeshComponent;
class UNiagaraSystem;
class USoundBase;
class UTacFirearmDefinition;
struct FTacBulletImpact;

/** Client-side cosmetic effects. Never created on a dedicated server, never influences gameplay. */
UCLASS()
class FPSGAME_API UTacEffectsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	void PlayMuzzleFlash(const UTacFirearmDefinition& Firearm, UMeshComponent& Mesh, bool bFirstPerson);
	void PlayTracer(const FVector& Muzzle, const FVector& End, bool bPrimary);
	void PlayImpact(const FTacBulletImpact& Impact, const FVector& BulletDirection);

	/** Low-passed report that carries across the map. */
	void PlayDistantShot(const UTacFirearmDefinition& Firearm, const FVector& Origin);

	/** Crack of a bullet passing close to the listener. */
	void PlayFlyby(const FVector& Origin, const FVector& Direction);

	void PlayEffect(UNiagaraSystem* System, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator, float Scale = 1.f);
	void PlaySound(USoundBase* Sound, const FVector& Location, class USoundAttenuation* Attenuation, float Volume = 1.f, float Pitch = 1.f);

private:
	bool GetViewer(FVector& OutLocation) const;

	/** Ring buffer: the oldest bullet hole is recycled. */
	TArray<TWeakObjectPtr<UDecalComponent>> Decals;
	int32 NextDecal = 0;
};
