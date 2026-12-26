#include "FX/TacEffectsSubsystem.h"

#include "Components/DecalComponent.h"
#include "Components/MeshComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Weapons/TacBallistics.h"

namespace
{
	constexpr int32 MaxDecals = 96;
	constexpr double DistantShotMinDistance = 2500.0;
	constexpr double FlybyRadius = 220.0;
	constexpr double MaxImpactEffectDistance = 9000.0;

	const FName TracerEndParameter(TEXT("TracerEnd"));
	const FName EffectScaleParameter(TEXT("EffectScale"));
}

bool UTacEffectsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

bool UTacEffectsSubsystem::GetViewer(FVector& OutLocation) const
{
	const APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	if (!Controller)
	{
		return false;
	}
	FRotator Rotation;
	Controller->GetPlayerViewPoint(OutLocation, Rotation);
	return true;
}

void UTacEffectsSubsystem::PlayEffect(UNiagaraSystem* System, const FVector& Location, const FRotator& Rotation, float Scale)
{
	if (System)
	{
		UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Location, Rotation, FVector(Scale), true, true, ENCPoolMethod::AutoRelease);
	}
}

void UTacEffectsSubsystem::PlaySound(USoundBase* Sound, const FVector& Location, USoundAttenuation* Attenuation, float Volume, float Pitch)
{
	if (Sound)
	{
		UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, Location, FRotator::ZeroRotator, Volume, Pitch, 0.f, Attenuation);
	}
}

void UTacEffectsSubsystem::PlayMuzzleFlash(const UTacFirearmDefinition& Firearm, UMeshComponent& Mesh, bool bFirstPerson)
{
	const FTacWeaponPresentation& Presentation = Firearm.Presentation;
	if (!Presentation.MuzzleEffect)
	{
		return;
	}
	UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAttached(Presentation.MuzzleEffect, &Mesh, NAME_None,
		Presentation.MuzzleOffset, FRotator::ZeroRotator, FVector(Presentation.EffectScale), EAttachLocation::KeepRelativeOffset, true, ENCPoolMethod::AutoRelease);
	if (Component)
	{
		Component->SetFirstPersonPrimitiveType(bFirstPerson ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::None);
	}
}

void UTacEffectsSubsystem::PlayTracer(const FVector& Muzzle, const FVector& End, bool bPrimary)
{
	UNiagaraSystem* System = UTacContent::Get().GetPresentation().TracerEffect;
	if (!System || !bPrimary || FVector::DistSquared(Muzzle, End) < FMath::Square(300.0))
	{
		return;
	}
	if (UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), System, Muzzle,
		(End - Muzzle).Rotation(), FVector::OneVector, true, false, ENCPoolMethod::AutoRelease))
	{
		Component->SetVariablePosition(TracerEndParameter, End);
		Component->Activate(true);
	}
}

void UTacEffectsSubsystem::PlayImpact(const FTacBulletImpact& Impact, const FVector& BulletDirection)
{
	FVector Viewer;
	if (!GetViewer(Viewer) || FVector::DistSquared(Viewer, Impact.Point) > FMath::Square(MaxImpactEffectDistance))
	{
		return;
	}

	const FTacSurfaceResponse& Response = UTacContent::Get().GetSurfaces().Find(Impact.Surface);
	PlayEffect(Response.ImpactEffect, Impact.Point + Impact.Normal * 0.5, Impact.Normal.Rotation());
	if (!Impact.bExit)
	{
		PlaySound(Response.ImpactSound, Impact.Point, UTacContent::Get().GetPresentation().FootstepAttenuation, 0.9f, FMath::FRandRange(0.92f, 1.08f));
	}

	if (Impact.bCharacter || !Response.ImpactDecal || !Impact.Component.IsValid())
	{
		return;
	}

	const FRotator Rotation = (-Impact.Normal).Rotation() + FRotator(0.0, 0.0, FMath::FRandRange(0.f, 360.f));
	const float Size = FMath::FRandRange(2.6f, 3.6f);		// Half the width, chipped rim included.
	UDecalComponent* Decal = UGameplayStatics::SpawnDecalAttached(Response.ImpactDecal, FVector(3.f, Size, Size), Impact.Component.Get(),
		NAME_None, Impact.Point, Rotation, EAttachLocation::KeepWorldPosition, 0.f);
	if (!Decal)
	{
		return;
	}
	Decal->SetFadeScreenSize(0.002f);

	if (Decals.Num() < MaxDecals)
	{
		Decals.Add(Decal);
		return;
	}
	if (UDecalComponent* Oldest = Decals[NextDecal].Get())
	{
		Oldest->DestroyComponent();
	}
	Decals[NextDecal] = Decal;
	NextDecal = (NextDecal + 1) % MaxDecals;
}

void UTacEffectsSubsystem::PlayDistantShot(const UTacFirearmDefinition& Firearm, const FVector& Origin)
{
	FVector Viewer;
	if (Firearm.Presentation.DistantFireSound && GetViewer(Viewer) && FVector::DistSquared(Viewer, Origin) > FMath::Square(DistantShotMinDistance))
	{
		PlaySound(Firearm.Presentation.DistantFireSound, Origin, UTacContent::Get().GetPresentation().DistantAttenuation);
	}
}

void UTacEffectsSubsystem::PlayFlyby(const FVector& Origin, const FVector& Direction)
{
	FVector Viewer;
	if (!GetViewer(Viewer))
	{
		return;
	}
	const double Along = (Viewer - Origin) | Direction;
	const FVector Closest = Origin + Direction * Along;
	if (Along > 400.0 && FVector::DistSquared(Closest, Viewer) < FMath::Square(FlybyRadius))
	{
		PlaySound(UTacContent::Get().GetPresentation().BulletFlyby, Closest, UTacContent::Get().GetPresentation().FootstepAttenuation, 0.8f, FMath::FRandRange(0.9f, 1.15f));
	}
}
