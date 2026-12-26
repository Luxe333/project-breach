#include "Weapons/TacMelee.h"

#include "Character/TacCharacter.h"
#include "Character/TacHitboxComponent.h"
#include "Character/TacInventoryComponent.h"
#include "Character/TacViewmodelComponent.h"
#include "CollisionQueryParams.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "FX/TacEffectsSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacProjectSettings.h"
#include "TimerManager.h"
#include "Weapons/TacBallistics.h"

namespace
{
	/** Rays per ring of the search cone. The centre ray is tried first, so good aim always wins. */
	constexpr int32 RaysPerRing = 8;

	/** Bots hear a blade only up close. */
	constexpr float StrikeNoiseRadius = 700.f;

	const FTacMeleeAttack& DefaultAttack()
	{
		static const FTacMeleeAttack Attack;
		return Attack;
	}
}

ATacMelee::ATacMelee()
{
	PrimaryActorTick.bCanEverTick = false;
}

const UTacMeleeDefinition* ATacMelee::GetMelee() const
{
	return Cast<UTacMeleeDefinition>(Definition);
}

const FTacMeleeAttack& ATacMelee::GetAttack(bool bThrust) const
{
	const UTacMeleeDefinition* Melee = GetMelee();
	return Melee ? (bThrust ? Melee->Thrust : Melee->Slash) : DefaultAttack();
}

// ---------------------------------------------------------------------------------------------------------------------
// Input on the controlling machine
// ---------------------------------------------------------------------------------------------------------------------

void ATacMelee::StartFire()
{
	bSlashHeld = true;
	BeginStrike(false);
}

void ATacMelee::StartAltFire()
{
	bThrustHeld = true;
	BeginStrike(true);
}

void ATacMelee::OnUnequipped()
{
	Super::OnUnequipped();
	bStrikePending = false;
	bSlashHeld = false;
	bThrustHeld = false;
	GetWorldTimerManager().ClearTimer(StrikeTimer);
	GetWorldTimerManager().ClearTimer(RepeatTimer);
}

void ATacMelee::BeginStrike(bool bThrust)
{
	const ATacCharacter* Character = GetCharacter();
	const double Now = GetNow();
	if (bStrikePending || Now < NextStrikeTime || !GetMelee() || !Character || !Character->IsAlive() || !IsReady()
		|| !Character->IsCombatAllowed() || Character->IsFireBlocked())
	{
		return;
	}
	const FTacMeleeAttack& Attack = GetAttack(bThrust);
	bStrikePending = true;
	bPendingThrust = bThrust;
	NextStrikeTime = Now + Attack.Interval;
	SlashVariant = bThrust ? SlashVariant : static_cast<uint8>((SlashVariant + 1) % 2);
	const uint8 Variant = bThrust ? 0 : SlashVariant;

	PlayStrike(bThrust, Variant);
	if (HasAuthority())
	{
		MulticastStrikeStarted(bThrust, Variant);
	}
	else
	{
		ServerStrikeStarted(bThrust, Variant);
	}
	GetWorldTimerManager().SetTimer(StrikeTimer, this, &ATacMelee::DeliverStrike, FMath::Max(0.01f, Attack.WindUp), false);
}

void ATacMelee::DeliverStrike()
{
	bStrikePending = false;
	ATacCharacter* Character = GetCharacter();
	if (!Character || !Character->IsAlive() || !bEquipped)
	{
		return;
	}

	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const FRotator Aim = Character->GetBaseAimRotation();
	FTacStrikeRequest Request;
	Request.bThrust = bPendingThrust;
	Request.ViewTime = static_cast<float>(GameState ? GameState->GetServerWorldTimeSeconds() : GetNow());
	Request.Origin = Character->GetShotOrigin();
	Request.AimPitch = FRotator::CompressAxisToShort(Aim.Pitch);
	Request.AimYaw = FRotator::CompressAxisToShort(Aim.Yaw);

	if (HasAuthority())
	{
		AuthorizeStrike(Request, true);
	}
	else
	{
		// Predict the impact so the blade lands on time for the attacker; the server decides the damage.
		FTacStrikeTarget Target;
		const UTacMeleeDefinition* Melee = GetMelee();
		if (Melee && FindTarget(*GetWorld(), *Character, *Melee, GetAttack(Request.bThrust), Request.Origin, Aim, -1.0, Target))
		{
			PlayImpact(Target);
		}
		ServerStrike(Request);
	}
	ContinueHeld();
}

void ATacMelee::ContinueHeld()
{
	// Holding the button keeps striking, as soon as the previous strike allows it.
	if (!bSlashHeld && !bThrustHeld)
	{
		return;
	}
	const float Delay = FMath::Max(0.01f, static_cast<float>(NextStrikeTime - GetNow()));
	GetWorldTimerManager().SetTimer(RepeatTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (bThrustHeld || bSlashHeld)
		{
			BeginStrike(bThrustHeld && !bSlashHeld);
		}
	}), Delay, false);
}

void ATacMelee::ServerStrikeStarted_Implementation(bool bThrust, uint8 Variant)
{
	// Cosmetic only: the strike itself is validated when it lands.
	MulticastStrikeStarted(bThrust, Variant);
}

void ATacMelee::MulticastStrikeStarted_Implementation(bool bThrust, uint8 Variant)
{
	if (!IsLocallyControlled())
	{
		PlayStrike(bThrust, Variant);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Authority
// ---------------------------------------------------------------------------------------------------------------------

bool ATacMelee::ServerStrike_Validate(const FTacStrikeRequest& Request)
{
	return FMath::IsFinite(Request.ViewTime) && !Request.Origin.ContainsNaN();
}

void ATacMelee::ServerStrike_Implementation(const FTacStrikeRequest& Request)
{
	AuthorizeStrike(Request, false);
}

void ATacMelee::AuthorizeStrike(const FTacStrikeRequest& Request, bool bTrusted)
{
	ATacCharacter* Character = GetCharacter();
	const UTacMeleeDefinition* Melee = GetMelee();
	const double Now = GetNow();
	if (!Character || !Melee)
	{
		return;
	}
	const FTacMeleeAttack& Attack = GetAttack(Request.bThrust);

	FVector Origin = Request.Origin;
	double RewindTime = Now;
	if (!bTrusted)
	{
		const float Tolerance = GetTimeTolerance();
		// The strike began one wind-up before it landed; that start must respect the previous strike's interval.
		const double Started = Now - Attack.WindUp;
		const bool bHeld = Character->IsAlive() && Character->GetInventory()->GetActiveWeapon() == this;
		if (!bHeld || !Character->IsCombatAllowed() || !IsReady() || Character->IsFireBlocked(Tolerance) || Started < ServerReadyTime - Tolerance)
		{
			++RejectedStrikes;
			UE_LOG(LogTacNet, Verbose, TEXT("%s: strike ignored"), *GetNameSafe(Character));
			return;
		}
		ServerReadyTime = FMath::Max(ServerReadyTime, Started) + Attack.Interval;

		const FVector ServerEye = Character->GetShotOrigin();
		const double Allowed = UTacProjectSettings::Get().OriginTolerance + Character->GetVelocity().Size() * 0.1;
		FHitResult Blocked;
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacStrikeOrigin), false, Character);
		if (FVector::DistSquared(ServerEye, Origin) > FMath::Square(Allowed)
			|| GetWorld()->LineTraceSingleByChannel(Blocked, ServerEye, Origin, TacCollision::Weapon, Params))
		{
			Origin = ServerEye;
		}
		RewindTime = FMath::Clamp(static_cast<double>(Request.ViewTime), Now - UTacProjectSettings::Get().MaxLagCompensation, Now);
	}
	else
	{
		ServerReadyTime = Now - Attack.WindUp + Attack.Interval;
	}

	const FRotator Aim(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(Request.AimPitch)), FRotator::DecompressAxisFromShort(Request.AimYaw), 0.0);
	FTacStrikeTarget Target;
	const bool bFound = FindTarget(*GetWorld(), *Character, *Melee, Attack, Origin, Aim, RewindTime, Target);
	Character->ReportNoise(StrikeNoiseRadius);
	if (!bFound)
	{
		return;
	}

	ATacCharacter* Victim = Target.Victim.Get();
	if (Victim)
	{
		FTacDamageInfo Info;
		Info.Damage = Target.bFromBehind ? Attack.BackDamage : Attack.Damage;
		Info.ArmorPenetration = Melee->ArmorPenetration;
		Info.Region = ETacHitRegion::Chest;
		Info.Instigator = Character->GetController();
		Info.Source = Melee;
		Info.Origin = Origin;
		const FTacDamageResult Result = Victim->ReceiveDamage(Info, Target.Point);
		UE_LOG(LogTacMatch, Verbose, TEXT("%s struck %s%s for %.0f"), *GetNameSafe(Character), *GetNameSafe(Victim), Target.bFromBehind ? TEXT(" from behind") : TEXT(""), Result.HealthLost);
		if (ATacPlayerController* Controller = Character->GetController<ATacPlayerController>(); Controller && Result.HealthLost > 0.f)
		{
			Controller->ClientConfirmHit(ETacHitRegion::Chest, Result.bKilled);
		}
	}
	MulticastStrikeImpact(Target.Point, Target.Normal, static_cast<uint8>(Target.Surface), Victim != nullptr);
}

bool ATacMelee::IsFromBehind(const FVector& AttackerLocation, const FVector& VictimLocation, const FVector& VictimFacing, float BackAngle)
{
	const FVector Travel = (VictimLocation - AttackerLocation).GetSafeNormal2D();
	const FVector Facing = VictimFacing.GetSafeNormal2D();
	return !Travel.IsNearlyZero() && FVector::DotProduct(Travel, Facing) >= FMath::Cos(FMath::DegreesToRadians(BackAngle));
}

bool ATacMelee::FindTarget(const UWorld& World, const ATacCharacter& Attacker, const UTacMeleeDefinition& Melee, const FTacMeleeAttack& Attack,
	const FVector& Origin, const FRotator& Aim, double RewindTime, FTacStrikeTarget& OutTarget)
{
	const UTacHitboxSubsystem* Hitboxes = World.GetSubsystem<UTacHitboxSubsystem>();
	const FVector Forward = Aim.Vector();
	const FRotationMatrix Frame(Aim);
	const FVector Right = Frame.GetUnitAxis(EAxis::Y);
	const FVector Up = Frame.GetUnitAxis(EAxis::Z);

	// Centre first, then two rings: the first ray that reaches an enemy decides.
	TArray<FVector, TInlineAllocator<1 + RaysPerRing * 2>> Directions;
	Directions.Add(Forward);
	for (const float Fraction : { 0.5f, 1.f })
	{
		const float Tilt = FMath::DegreesToRadians(Melee.SearchAngle * Fraction);
		for (int32 Ray = 0; Ray < RaysPerRing; ++Ray)
		{
			const float Around = UE_TWO_PI * (Ray + Fraction * 0.5f) / RaysPerRing;
			const FVector Sideways = Right * FMath::Cos(Around) + Up * FMath::Sin(Around);
			Directions.Add((Forward * FMath::Cos(Tilt) + Sideways * FMath::Sin(Tilt)).GetSafeNormal());
		}
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TacStrike), false, &Attacker);
	Params.bReturnPhysicalMaterial = true;
	const TArray<const AActor*, TInlineAllocator<1>> Ignored = { &Attacker };

	FHitResult Wall;
	const bool bWall = World.LineTraceSingleByChannel(Wall, Origin, Origin + Forward * Attack.Range, TacCollision::Weapon, Params);
	for (const FVector& Direction : Directions)
	{
		FTacHitboxHit Hit;
		if (!Hitboxes || !Hitboxes->Raycast(RewindTime, Origin, Direction, Attack.Range, Ignored, Hit))
		{
			continue;
		}
		ATacCharacter* Victim = Cast<ATacCharacter>(Hit.Actor.Get());
		if (!Victim || !Victim->IsAlive() || Attacker.IsFriendly(Victim))
		{
			continue;
		}
		FHitResult Cover;
		if (World.LineTraceSingleByChannel(Cover, Origin, Hit.Point, TacCollision::Weapon, Params))
		{
			continue;	// A wall, door or crate between the blade and the body.
		}
		OutTarget.Victim = Victim;
		OutTarget.Point = Hit.Point;
		OutTarget.Normal = Hit.Normal;
		OutTarget.Surface = TacSurface::Flesh;
		OutTarget.bWorld = false;
		OutTarget.bFromBehind = IsFromBehind(Attacker.GetActorLocation(), Victim->GetActorLocation(), Victim->GetActorForwardVector(), Melee.BackAngle);
		return true;
	}
	if (bWall)
	{
		OutTarget.Point = Wall.ImpactPoint;
		OutTarget.Normal = Wall.ImpactNormal;
		OutTarget.Surface = UPhysicalMaterial::DetermineSurfaceType(Wall.PhysMaterial.Get());
		OutTarget.bWorld = true;
		return true;
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Presentation
// ---------------------------------------------------------------------------------------------------------------------

void ATacMelee::PlayStrike(bool bThrust, uint8 Variant)
{
	ATacCharacter* Character = GetCharacter();
	if (!Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FTacMeleeAttack& Attack = GetAttack(bThrust);
	Character->NotifyStrike(bThrust, Variant, Attack.WindUp);
	PlayWeaponSound(Attack.SwingSound, 0.8f);
}

void ATacMelee::MulticastStrikeImpact_Implementation(FVector_NetQuantize Point, FVector_NetQuantizeNormal Normal, uint8 Surface, bool bBody)
{
	if (IsLocallyControlled() && !HasAuthority())
	{
		return;		// Already predicted.
	}
	FTacStrikeTarget Target;
	Target.Point = Point;
	Target.Normal = Normal;
	Target.Surface = static_cast<EPhysicalSurface>(Surface);
	Target.bWorld = !bBody;
	PlayImpact(Target);
}

void ATacMelee::PlayImpact(const FTacStrikeTarget& Target)
{
	const UTacMeleeDefinition* Melee = GetMelee();
	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (!Melee || !Effects || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Target.bWorld)
	{
		// The surface's own dust and sound, without the bullet hole.
		FTacBulletImpact Impact;
		Impact.Point = Target.Point;
		Impact.Normal = Target.Normal;
		Impact.Surface = Target.Surface;
		Effects->PlayImpact(Impact, -Target.Normal);
	}
	PlayWeaponSound(Target.bWorld ? Melee->WallHitSound : Melee->BodyHitSound, 0.9f);
}
