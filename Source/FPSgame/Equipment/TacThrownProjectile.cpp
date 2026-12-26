#include "Equipment/TacThrownProjectile.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Core/TacTypes.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/TacFireVolume.h"
#include "Equipment/TacSmokeVolume.h"
#include "FX/TacEffectsSubsystem.h"
#include "Equipment/TacTossMovement.h"
#include "Net/UnrealNetwork.h"
#include "Player/TacPlayerController.h"
#include "TimerManager.h"
#include "Weapons/TacFirearm.h"

ATacThrownProjectile::ATacThrownProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(60.f);

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(CollisionRadius);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(TacCollision::Projectile);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Collision->SetCanEverAffectNavigation(false);
	RootComponent = Collision;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);

	Movement = CreateDefaultSubobject<UTacTossMovement>(TEXT("Movement"));
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.42f;
	Movement->Friction = 0.28f;
	Movement->BounceVelocityStopSimulatingThreshold = 38.f;
	Movement->ProjectileGravityScale = 1.f;
	Movement->bRotationFollowsVelocity = false;
	// Fixed small steps: the same throw lands in the same place at any server frame rate.
	Movement->bForceSubStepping = true;
	Movement->MaxSimulationTimeStep = 1.f / 120.f;
	Movement->MaxSimulationIterations = 16;
}

void ATacThrownProjectile::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacThrownProjectile, Definition, COND_InitialOnly);
}

ATacThrownProjectile* ATacThrownProjectile::Launch(ATacCharacter& Thrower, const UTacThrowableDefinition& InDefinition, const FVector& Location, const FVector& Velocity)
{
	const FTransform Transform(FRotator(0., Thrower.GetActorRotation().Yaw, 0.), Location);
	ATacThrownProjectile* Projectile = Thrower.GetWorld()->SpawnActorDeferred<ATacThrownProjectile>(InDefinition.ProjectileClass, Transform,
		Thrower.GetController(), &Thrower, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Projectile->Definition = &InDefinition;
	Projectile->Movement->Velocity = Velocity;
	Projectile->FinishSpawning(Transform);
	return Projectile;
}

void ATacThrownProjectile::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Definition();
	if (HasAuthority())
	{
		Movement->OnProjectileBounce.AddDynamic(this, &ATacThrownProjectile::HandleBounce);
		if (Definition && Definition->FuseTime > 0.f)
		{
			GetWorldTimerManager().SetTimer(FuseTimer, this, &ATacThrownProjectile::HandleFuse, Definition->FuseTime, false);
		}
		SetLifeSpan(40.f);	// Safety net, e.g. for a projectile that falls out of the map.
	}
}

void ATacThrownProjectile::OnRep_Definition()
{
	if (Definition)
	{
		Mesh->SetStaticMesh(Definition->Presentation.BodyMesh);
	}
}

void ATacThrownProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// Cosmetic tumble proportional to speed.
	if (GetNetMode() != NM_DedicatedServer)
	{
		const double Speed = GetVelocity().Size();
		if (Speed > 20.0)
		{
			Mesh->AddLocalRotation(FRotator(Speed * 0.55 * DeltaSeconds, Speed * 0.2 * DeltaSeconds, 0.0));
		}
	}
}

void ATacThrownProjectile::HandleBounce(const FHitResult& Hit, const FVector& ImpactVelocity)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (ImpactVelocity.SizeSquared() > FMath::Square(90.0) && Now - LastBounceTime > 0.08)
	{
		LastBounceTime = Now;
		MulticastBounce(Hit.ImpactPoint);
	}
	OnImpact(Hit);
}

void ATacThrownProjectile::MulticastBounce_Implementation(FVector_NetQuantize Location)
{
	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (Effects && Definition)
	{
		Effects->PlaySound(Definition->BounceSound, Location, UTacContent::Get().GetPresentation().FootstepAttenuation, 0.9f, FMath::FRandRange(0.94f, 1.06f));
	}
}

void ATacThrownProjectile::Activate(float Linger)
{
	if (bActivated || !HasAuthority())
	{
		return;
	}
	bActivated = true;
	GetWorldTimerManager().ClearTimer(FuseTimer);
	ApplyEffect();
	MulticastActivated(GetActorLocation());
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	SetLifeSpan(FMath::Max(Linger, 0.1f));
}

void ATacThrownProjectile::MulticastActivated_Implementation(FVector_NetQuantize Location)
{
	if (GetNetMode() != NM_DedicatedServer)
	{
		Mesh->SetVisibility(false);
		PlayActivationEffects(Location);
	}
}

void ATacThrownProjectile::PlayActivationEffects(const FVector& Location)
{
	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (Effects && Definition)
	{
		Effects->PlayEffect(Definition->ActivateEffect, Location);
		Effects->PlaySound(Definition->ActivateSound, Location, UTacContent::Get().GetPresentation().WeaponAttenuation);
	}
}

ATacCharacter* ATacThrownProjectile::GetThrower() const
{
	return Cast<ATacCharacter>(GetInstigator());
}

AController* ATacThrownProjectile::GetThrowerController() const
{
	return Cast<AController>(GetOwner());
}

float ATacThrownProjectile::GetExposure(const FVector& From, const ATacCharacter& Character) const
{
	// Three representative points. Partial cover gives partial protection.
	const FVector Center = Character.GetActorLocation();
	const double HalfHeight = Character.GetSimpleCollisionHalfHeight();
	const FVector Points[3] = { Character.GetShotOrigin(), Center, Center - FVector(0., 0., HalfHeight * 0.7) };

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TacExposure), false, this);
	Params.AddIgnoredActor(&Character);
	int32 Visible = 0;
	for (const FVector& Point : Points)
	{
		FHitResult Hit;
		// Raised a little so that a charge lying on the floor is not hidden by the floor itself.
		Visible += GetWorld()->LineTraceSingleByChannel(Hit, From + FVector(0., 0., 8.), Point, TacCollision::Weapon, Params) ? 0 : 1;
	}
	return Visible / 3.f;
}

// ---------------------------------------------------------------------------------------------------------------------
// RIVET
// ---------------------------------------------------------------------------------------------------------------------

void ATacFragProjectile::ApplyEffect()
{
	const FVector Center = GetActorLocation();
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		ATacCharacter* Character = *It;
		if (!Character->IsAlive())
		{
			continue;
		}
		const double Distance = FMath::Max(0.0, FVector::Dist(Center, Character->GetActorLocation()) - 40.0);
		if (Distance >= Definition->EffectRadius)
		{
			continue;
		}
		const float Exposure = GetExposure(Center, *Character);
		if (Exposure <= 0.f)
		{
			continue;
		}

		const float Falloff = FMath::Square(1.f - static_cast<float>(Distance / Definition->EffectRadius));
		FTacDamageInfo Info;
		Info.Damage = Definition->EffectDamage * Falloff * FMath::Lerp(0.5f, 1.f, Exposure);
		Info.ArmorPenetration = Definition->ArmorPenetration;
		Info.Region = ETacHitRegion::Chest;
		Info.Instigator = GetThrowerController();
		Info.Source = Definition;
		Info.Origin = Center;

		const FTacDamageResult Result = Character->ReceiveDamage(Info, Character->GetActorLocation());
		ATacPlayerController* ThrowerController = Cast<ATacPlayerController>(GetThrowerController());
		if (ThrowerController && Result.HealthLost > 0.f && GetThrower() && !GetThrower()->IsFriendly(Character))
		{
			ThrowerController->ClientConfirmHit(ETacHitRegion::Chest, Result.bKilled);
		}
	}

	if (UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>())
	{
		Smoke->Disperse(Center, Definition->EffectRadius * 0.6f, 2.2f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// FOGBANK
// ---------------------------------------------------------------------------------------------------------------------

void ATacSmokeProjectile::OnFuseExpired()
{
	bFuseDone = true;
}

void ATacSmokeProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && bFuseDone && !bActivated)
	{
		// Wait until it stops rolling, so players can bank it around corners, but never longer than two seconds.
		WaitTime += DeltaSeconds;
		if (GetVelocity().SizeSquared() < FMath::Square(60.0) || WaitTime > 2.f)
		{
			Activate();
		}
	}
}

void ATacSmokeProjectile::ApplyEffect()
{
	const FTransform Transform(GetActorLocation());
	ATacSmokeVolume* Volume = GetWorld()->SpawnActorDeferred<ATacSmokeVolume>(ATacSmokeVolume::StaticClass(), Transform, nullptr, GetInstigator(),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Volume->InitializeSmoke(Definition->EffectDuration, Definition->EffectRadius);
	Volume->FinishSpawning(Transform);
}

// ---------------------------------------------------------------------------------------------------------------------
// ARCFLASH
// ---------------------------------------------------------------------------------------------------------------------

float ATacFlashProjectile::ComputeBlindness(const FVector& EyeLocation, const FVector& LookDirection, const FVector& FlashLocation, float Radius)
{
	const FVector ToFlash = FlashLocation - EyeLocation;
	const float Distance = static_cast<float>(ToFlash.Size());
	if (Distance >= Radius)
	{
		return 0.f;
	}
	const float Facing = static_cast<float>(ToFlash.GetSafeNormal() | LookDirection);

	// Full effect inside the field of view (about 50 degrees off axis), dropping to a weak residue when turned away.
	const float AngleFactor = FMath::GetMappedRangeValueClamped(FVector2f(-0.3f, 0.62f), FVector2f(0.12f, 1.f), Facing);
	const float DistanceFactor = 1.f - FMath::Square(Distance / Radius);
	return FMath::Clamp(AngleFactor * DistanceFactor, 0.f, 1.f);
}

void ATacFlashProjectile::ApplyEffect()
{
	const FVector Center = GetActorLocation() + FVector(0., 0., 6.);
	const UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>();
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		ATacCharacter* Character = *It;
		if (!Character->IsAlive())
		{
			continue;
		}

		const FVector Eye = Character->GetShotOrigin();
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(TacFlash), false, this);
		Params.AddIgnoredActor(Character);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Center, Eye, TacCollision::Weapon, Params) || (Smoke && Smoke->IsSegmentObscured(Center, Eye)))
		{
			continue;
		}

		const float Strength = ComputeBlindness(Eye, Character->GetBaseAimRotation().Vector(), Center, Definition->EffectRadius);
		if (Strength > 0.03f)
		{
			Character->ApplyBlindness(Strength, Definition->EffectDuration * Strength);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// SLAG
// ---------------------------------------------------------------------------------------------------------------------

void ATacIncendiaryProjectile::OnImpact(const FHitResult& Hit)
{
	if (!bActivated && Hit.ImpactNormal.Z > 0.6)
	{
		BurstLocation = Hit.ImpactPoint;
		bHasSurface = true;
		Activate();
	}
}

void ATacIncendiaryProjectile::OnFuseExpired()
{
	// Burst in the air: the burning mass falls on whatever floor is close below. Too high and it simply burns out.
	FHitResult Hit;
	const FVector Start = GetActorLocation();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacSlag), false, this);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, Start - FVector(0., 0., 450.), FCollisionObjectQueryParams(ECC_WorldStatic), Params))
	{
		BurstLocation = Hit.ImpactPoint;
		bHasSurface = true;
	}
	Activate();
}

void ATacIncendiaryProjectile::ApplyEffect()
{
	if (!bHasSurface)
	{
		return;
	}
	const FTransform Transform(BurstLocation);
	ATacFireVolume* Fire = GetWorld()->SpawnActorDeferred<ATacFireVolume>(ATacFireVolume::StaticClass(), Transform, GetOwner(), GetInstigator(),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Fire->InitializeFire(Definition);
	Fire->FinishSpawning(Transform);
}

// ---------------------------------------------------------------------------------------------------------------------
// ECHO BUOY
// ---------------------------------------------------------------------------------------------------------------------

void ATacDecoyProjectile::OnFuseExpired()
{
	// Mimic the best gun the thrower carries, so the bluff is plausible for their economy.
	if (const ATacCharacter* Thrower = GetThrower())
	{
		for (const ETacEquipSlot Slot : { ETacEquipSlot::Primary, ETacEquipSlot::Sidearm })
		{
			if (const ATacFirearm* Firearm = Cast<ATacFirearm>(Thrower->GetInventory()->FindInSlot(Slot)))
			{
				MimickedWeapon = Firearm->GetFirearm();
				break;
			}
		}
	}
	if (!MimickedWeapon)
	{
		MimickedWeapon = UTacContent::Get().GetCatalog().StartingSidearm;
	}
	EndTime = GetWorld()->GetTimeSeconds() + Definition->EffectDuration;
	EmitBurst();
}

void ATacDecoyProjectile::EmitBurst()
{
	if (GetWorld()->GetTimeSeconds() >= EndTime || !MimickedWeapon)
	{
		Activate();
		return;
	}
	if (ShotsLeftInBurst <= 0)
	{
		ShotsLeftInBurst = MimickedWeapon->Fire.Mode == ETacFireMode::Automatic ? FMath::RandRange(2, 6) : FMath::RandRange(1, 3);
	}
	MulticastFakeShot(MimickedWeapon);
	--ShotsLeftInBurst;

	const float Interval = MimickedWeapon->Fire.GetShotInterval();
	const float Delay = ShotsLeftInBurst > 0 ? FMath::Max(Interval, 0.07f) : FMath::FRandRange(0.8f, 2.4f);
	GetWorldTimerManager().SetTimer(EmitTimer, this, &ATacDecoyProjectile::EmitBurst, Delay, false);
}

void ATacDecoyProjectile::MulticastFakeShot_Implementation(const UTacFirearmDefinition* Firearm)
{
	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (Effects && Firearm)
	{
		Effects->PlaySound(Firearm->Presentation.FireSound, GetActorLocation(), UTacContent::Get().GetPresentation().WeaponAttenuation);
		Effects->PlayDistantShot(*Firearm, GetActorLocation());
	}
}
