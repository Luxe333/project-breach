#include "Character/TacFootstepComponent.h"

#include "Character/TacCharacter.h"
#include "CollisionQueryParams.h"
#include "Core/TacContent.h"
#include "Core/TacTypes.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "FX/TacEffectsSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Movement/TacCharacterMovement.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace
{
	/** Distance between two steps at running speed. */
	constexpr float StrideLength = 190.f;

	constexpr float FootstepNoiseRadius = 1500.f;
	constexpr float LandingNoiseRadius = 1800.f;
}

UTacFootstepComponent::UTacFootstepComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

EPhysicalSurface UTacFootstepComponent::FindSurface() const
{
	const FVector Location = GetOwner()->GetActorLocation();
	const double HalfHeight = GetOwner()->GetSimpleCollisionHalfHeight();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TacFootstep), false, GetOwner());
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Location, Location - FVector(0., 0., HalfHeight + 40.), TacCollision::Weapon, Params))
	{
		return UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
	}
	return SurfaceType_Default;
}

void UTacFootstepComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const ATacCharacter* Character = CastChecked<ATacCharacter>(GetOwner());
	const UTacCharacterMovement* Movement = Character->GetTacMovement();
	const bool bFalling = Movement->IsFalling();
	if (bFalling && !bWasFalling && Movement->Velocity.Z > 200.0)
	{
		PlayJump();
	}
	bWasFalling = bFalling;

	const float Speed = static_cast<float>(Movement->Velocity.Size2D());
	if (!Character->IsAlive() || bFalling || Speed < 30.f)
	{
		Distance = StrideLength * 0.6f;		// The first step after standing still comes early.
		return;
	}
	Distance += Speed * DeltaTime;
	if (Distance >= StrideLength)
	{
		Distance -= StrideLength;
		Step();
	}
}

void UTacFootstepComponent::Step()
{
	ATacCharacter* Character = CastChecked<ATacCharacter>(GetOwner());
	if (Character->GetTacMovement()->IsQuiet())
	{
		return;		// Walking and crouching are silent for everybody, including the player.
	}
	if (Character->HasAuthority())
	{
		Character->ReportNoise(FootstepNoiseRadius);
	}

	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (!Effects)
	{
		return;
	}
	USoundBase* Sound = UTacContent::Get().GetSurfaces().Find(FindSurface()).FootstepSound;
	const float Volume = Character->IsSprinting() ? 1.15f : 1.f;
	const float Pitch = FMath::FRandRange(0.92f, 1.08f);
	if (Character->IsLocallyViewed())
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume * 0.45f, Pitch);
	}
	else
	{
		const FVector Feet = Character->GetActorLocation() - FVector(0., 0., Character->GetSimpleCollisionHalfHeight());
		Effects->PlaySound(Sound, Feet, UTacContent::Get().GetPresentation().FootstepAttenuation, Volume, Pitch);
	}
}

void UTacFootstepComponent::PlayJump()
{
	const ATacCharacter* Character = CastChecked<ATacCharacter>(GetOwner());
	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	if (Character->IsLocallyViewed())
	{
		UGameplayStatics::PlaySound2D(this, Presentation.JumpSound, 0.5f);
	}
	else if (UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>())
	{
		Effects->PlaySound(Presentation.JumpSound, Character->GetActorLocation(), Presentation.FootstepAttenuation, 0.8f);
	}
}

void UTacFootstepComponent::PlayLanding(float FallSpeed)
{
	ATacCharacter* Character = CastChecked<ATacCharacter>(GetOwner());
	if (Character->HasAuthority())
	{
		Character->ReportNoise(LandingNoiseRadius);
	}
	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (!Effects)
	{
		return;
	}
	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	const float Volume = FMath::GetMappedRangeValueClamped(FVector2f(200.f, 900.f), FVector2f(0.5f, 1.2f), FallSpeed);
	if (Character->IsLocallyViewed())
	{
		UGameplayStatics::PlaySound2D(this, Presentation.LandSound, Volume * 0.6f);
	}
	else
	{
		Effects->PlaySound(Presentation.LandSound, Character->GetActorLocation(), Presentation.FootstepAttenuation, Volume);
	}
}
