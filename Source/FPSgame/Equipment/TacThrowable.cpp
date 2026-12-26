#include "Equipment/TacThrowable.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "Equipment/TacThrownProjectile.h"
#include "Net/UnrealNetwork.h"
#include "Settings/TacProjectSettings.h"
#include "TimerManager.h"

void ATacThrowable::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacThrowable, Count, COND_OwnerOnly);
}

const UTacThrowableDefinition* ATacThrowable::GetThrowable() const
{
	return Cast<UTacThrowableDefinition>(Definition);
}

void ATacThrowable::OnEquipped()
{
	Super::OnEquipped();
	bPrimed = false;
	bThrowPending = false;
}

void ATacThrowable::OnUnequipped()
{
	Super::OnUnequipped();
	bPrimed = false;
	bThrowPending = false;
	GetWorldTimerManager().ClearTimer(ReleaseTimer);
}

void ATacThrowable::Prime(bool bInLob)
{
	const ATacCharacter* Character = GetCharacter();
	if (bThrowPending || Count <= 0 || !IsReady() || !Character || !Character->IsCombatAllowed() || Character->IsFireBlocked())
	{
		return;
	}
	bPrimed = true;
	bLob = bInLob;
}

void ATacThrowable::Release()
{
	if (!bPrimed || bThrowPending || !GetThrowable())
	{
		return;
	}
	bPrimed = false;
	bThrowPending = true;
	GetCharacter()->NotifyThrow();
	GetWorldTimerManager().SetTimer(ReleaseTimer, this, &ATacThrowable::SendThrow, FMath::Max(0.01f, GetThrowable()->ReleaseDelay), false);
}

void ATacThrowable::SendThrow()
{
	const ATacCharacter* Character = GetCharacter();
	if (!Character || !Character->IsAlive() || !bEquipped)
	{
		bThrowPending = false;
		return;
	}
	const FRotator Aim = Character->GetBaseAimRotation();
	const uint16 Pitch = FRotator::CompressAxisToShort(Aim.Pitch);
	const uint16 Yaw = FRotator::CompressAxisToShort(Aim.Yaw);
	if (HasAuthority())
	{
		ServerThrow_Implementation(Character->GetShotOrigin(), Pitch, Yaw, bLob);
	}
	else
	{
		ServerThrow(Character->GetShotOrigin(), Pitch, Yaw, bLob);
	}
}

void ATacThrowable::ThrowTowards(const FRotator& Aim, bool bInLob)
{
	if (HasAuthority() && Count > 0)
	{
		ServerThrow_Implementation(GetCharacter()->GetShotOrigin(), FRotator::CompressAxisToShort(Aim.Pitch), FRotator::CompressAxisToShort(Aim.Yaw), bInLob);
	}
}

void ATacThrowable::ComputeThrow(const UTacThrowableDefinition& InDefinition, const FVector& Eye, const FRotator& Aim, const FVector& ThrowerVelocity,
	bool bInLob, FVector& OutLocation, FVector& OutVelocity)
{
	// A few degrees of loft make the arc start where the hand is without moving the aim point at short range.
	FRotator Launch = Aim;
	Launch.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Aim.Pitch) + (bInLob ? 12.0 : 7.0), -89.0, 89.0);
	OutLocation = Eye + Aim.Vector() * 28.0 + FRotationMatrix(Aim).GetUnitAxis(EAxis::Z) * (bInLob ? -24.0 : -2.0);
	OutVelocity = Launch.Vector() * (bInLob ? InDefinition.LobSpeed : InDefinition.ThrowSpeed) + ThrowerVelocity * InDefinition.InheritVelocity;
}

bool ATacThrowable::ServerThrow_Validate(FVector_NetQuantize10 Eye, uint16 AimPitch, uint16 AimYaw, bool bInLob)
{
	return !Eye.ContainsNaN();
}

void ATacThrowable::ServerThrow_Implementation(FVector_NetQuantize10 Eye, uint16 AimPitch, uint16 AimYaw, bool bInLob)
{
	ATacCharacter* Character = GetCharacter();
	const UTacThrowableDefinition* Throwable = GetThrowable();
	if (!Character || !Throwable || !Throwable->ProjectileClass || Count <= 0 || !Character->IsAlive() || !IsReady() || !Character->IsCombatAllowed()
		|| Character->GetInventory()->GetActiveWeapon() != this)
	{
		return;
	}

	FVector Origin = Eye;
	const FVector ServerEye = Character->GetShotOrigin();
	if (FVector::DistSquared(Origin, ServerEye) > FMath::Square(UTacProjectSettings::Get().OriginTolerance))
	{
		Origin = ServerEye;
	}

	const FRotator Aim(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(AimPitch)), FRotator::DecompressAxisFromShort(AimYaw), 0.0);
	FVector Location;
	FVector Velocity;
	ComputeThrow(*Throwable, Origin, Aim, Character->GetVelocity(), bInLob, Location, Velocity);

	// Standing against a wall must not put the projectile inside or behind it.
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacThrow), false, Character);
	if (GetWorld()->SweepSingleByObjectType(Hit, ServerEye, Location, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic),
		FCollisionShape::MakeSphere(ATacThrownProjectile::CollisionRadius + 1.f), Params))
	{
		Location = Hit.Location;
	}

	ATacThrownProjectile::Launch(*Character, *Throwable, Location, Velocity);
	MulticastThrown();

	--Count;
	bThrowPending = false;
	if (Count <= 0)
	{
		Character->GetInventory()->RemoveWeapon(this);
	}
	else
	{
		EquipFinishTime = GetNow() + Throwable->EquipTime;
		Character->GetInventory()->OnChanged.Broadcast();
	}
}

void ATacThrowable::MulticastThrown_Implementation()
{
	ATacCharacter* Character = GetCharacter();
	if (!Character)
	{
		return;
	}
	if (Character->IsLocallyControlled())
	{
		bThrowPending = false;
		if (!HasAuthority() && Definition)
		{
			EquipFinishTime = GetNow() + Definition->EquipTime;
		}
	}
	else
	{
		Character->NotifyThrow();
	}
}
