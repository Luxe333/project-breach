#include "Weapons/TacFirearm.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacHitboxComponent.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "Equipment/TacSmokeVolume.h"
#include "FPSgame.h"
#include "FX/TacEffectsSubsystem.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/GameplayStatics.h"
#include "Movement/TacCharacterMovement.h"
#include "Net/UnrealNetwork.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacProjectSettings.h"
#include "Weapons/TacBallistics.h"

namespace
{
	/** Window in which a click made slightly too early still counts. Keeps fast tapping from swallowing inputs. */
	constexpr double SemiAutoBufferTime = 0.12;

	/** Shots a single frame may catch up on after a hitch. */
	constexpr int32 MaxShotsPerFrame = 3;

	/** Rounding slack between two shot timestamps. */
	constexpr float ShotSpacingSlack = 0.015f;

	/** Burstiness the server accepts on arrival. Covers packet loss recovery; the average rate stays exact. */
	constexpr double ArrivalCredit = 0.25;

	/** Accepted range of client shot times relative to the server clock. */
	constexpr double MaxShotAge = 0.75;
	constexpr double MaxShotLead = 0.06;

	/** How far back the server looks for evidence of the movement state a client claims. */
	constexpr double StanceWindow = 0.2;

	constexpr float SpeedFractionScale = 200.f;

	/** Distance at which bots can place a gunshot. */
	constexpr float ShotNoiseRadius = 5000.f;

	/** Points of the reload at which the magazine leaves, enters and the action is charged. */
	constexpr float ReloadOutPoint = 0.16f;
	constexpr float ReloadInPoint = 0.58f;
	constexpr float ReloadChargePoint = 0.84f;

	/** Same rounding FVector_NetQuantize10 applies on the wire, done up front so the prediction uses the sent value. */
	FVector QuantizeOrigin(const FVector& Value)
	{
		return FVector(FMath::RoundToDouble(Value.X * 10.0), FMath::RoundToDouble(Value.Y * 10.0), FMath::RoundToDouble(Value.Z * 10.0)) / 10.0;
	}

	const TCHAR* LexRejection(ETacShotRejection Rejection)
	{
		switch (Rejection)
		{
		case ETacShotRejection::NotHeld:		return TEXT("weapon not held");
		case ETacShotRejection::NotReady:		return TEXT("weapon not ready");
		case ETacShotRejection::PhaseForbids:	return TEXT("combat not allowed in this phase");
		case ETacShotRejection::Reloading:		return TEXT("reloading");
		case ETacShotRejection::Empty:			return TEXT("magazine empty");
		case ETacShotRejection::TooFast:		return TEXT("faster than the fire rate");
		case ETacShotRejection::BadTimestamp:	return TEXT("implausible timestamp");
		case ETacShotRejection::Sprinting:		return TEXT("sprinting");
		default:								return TEXT("none");
		}
	}
}

void FTacShotRequest::SetAim(const FRotator& Aim)
{
	AimPitch = FRotator::CompressAxisToShort(Aim.Pitch);
	AimYaw = FRotator::CompressAxisToShort(Aim.Yaw);
}

FRotator FTacShotRequest::GetAim() const
{
	return FRotator(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(AimPitch)), FRotator::DecompressAxisFromShort(AimYaw), 0.0);
}

ATacFirearm::ATacFirearm()
{
}

void ATacFirearm::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacFirearm, AmmoState, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATacFirearm, SpreadSalt, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATacFirearm, ReloadEffectCounter, COND_SkipOwner);
}

void ATacFirearm::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		SpreadSalt = FMath::Rand32() ^ FPlatformTime::Cycles();
	}
}

const UTacFirearmDefinition* ATacFirearm::GetFirearm() const
{
	return Cast<UTacFirearmDefinition>(Definition);
}

void ATacFirearm::OnDefinitionReady()
{
	if (HasAuthority())
	{
		Refill();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Equip
// ---------------------------------------------------------------------------------------------------------------------

void ATacFirearm::OnEquipped()
{
	Super::OnEquipped();
	Spray.Reset();
	bTriggerHeld = false;
	bShotQueued = false;
	BurstRemaining = 0;
	NextFireTime = EquipFinishTime;
	ScopeLevel = 0;
	CancelReload();
	UpdateTickEnabled();
}

void ATacFirearm::OnUnequipped()
{
	Super::OnUnequipped();
	bTriggerHeld = false;
	bShotQueued = false;
	BurstRemaining = 0;
	ScopeLevel = 0;
	CancelReload();
	UpdateTickEnabled();
}

void ATacFirearm::UpdateTickEnabled()
{
	SetActorTickEnabled(bReloading || bTriggerHeld || bShotQueued || BurstRemaining > 0);
}

void ATacFirearm::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateReload();
	if (IsLocallyControlled())
	{
		UpdateFiring();
	}
	UpdateTickEnabled();
}

// ---------------------------------------------------------------------------------------------------------------------
// Trigger
// ---------------------------------------------------------------------------------------------------------------------

void ATacFirearm::StartFire()
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	if (!Firearm)
	{
		return;
	}

	bTriggerHeld = true;
	const double Now = GetNow();

	if (bReloading && Firearm->Ammo.bShellByShell && Magazine > 0)
	{
		CancelReload();		// The server does the same when the shot arrives.
	}

	if (Magazine <= 0 && !bReloading && IsReady())
	{
		PlayWeaponSound(UTacContent::Get().GetPresentation().DryFire);
		RequestReload();
		bTriggerHeld = false;
		return;
	}

	if (Firearm->Fire.Mode != ETacFireMode::Automatic)
	{
		bShotQueued = true;
		ShotQueueExpiry = FMath::Max(Now, FMath::Min(NextFireTime, Now + SemiAutoBufferTime)) + SemiAutoBufferTime;
	}

	// Fire within this very frame: input latency matters more than tidiness.
	UpdateFiring();
	UpdateTickEnabled();
}

void ATacFirearm::StopFire()
{
	bTriggerHeld = false;
	UpdateTickEnabled();
}

bool ATacFirearm::WantsToFire(double Now) const
{
	if (BurstRemaining > 0)
	{
		return true;
	}
	return GetFirearm()->Fire.Mode == ETacFireMode::Automatic ? bTriggerHeld : bShotQueued && Now <= ShotQueueExpiry;
}

bool ATacFirearm::CanFire() const
{
	const ATacCharacter* Character = GetCharacter();
	return Character && Character->IsAlive() && IsReady() && !bReloading && Magazine > 0
		&& Character->IsCombatAllowed() && !Character->IsFireBlocked();
}

void ATacFirearm::UpdateFiring()
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	if (!Firearm)
	{
		return;
	}

	const double Now = GetNow();
	for (int32 ShotsThisFrame = 0; ShotsThisFrame < MaxShotsPerFrame && WantsToFire(Now); ++ShotsThisFrame)
	{
		if (!CanFire())
		{
			BurstRemaining = 0;
			break;
		}
		if (Now < NextFireTime)
		{
			break;
		}

		const FTacFireProfile& Fire = Firearm->Fire;
		const double Interval = Fire.GetShotInterval();

		// Shots are stamped with the time they were due, not with the frame they were processed in. The fire rate is
		// therefore exact at any frame rate. After a pause the clock restarts from now.
		const double ShotTime = Now - NextFireTime > Interval ? Now : NextFireTime;

		if (Fire.Mode == ETacFireMode::Burst)
		{
			if (BurstRemaining == 0)
			{
				BurstRemaining = Fire.BurstCount;
				bShotQueued = false;
			}
			--BurstRemaining;
			NextFireTime = ShotTime + (BurstRemaining > 0 ? Interval : Fire.BurstCooldown);
		}
		else
		{
			bShotQueued = false;
			NextFireTime = ShotTime + Interval;
		}

		FireOnce(ShotTime);

		if (Magazine <= 0)
		{
			BurstRemaining = 0;
			break;
		}
	}

	if (bShotQueued && Now > ShotQueueExpiry)
	{
		bShotQueued = false;
	}
}

FTacShotRequest ATacFirearm::BuildRequest(double ShotTime)
{
	const ATacCharacter* Character = GetCharacter();
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double LocalNow = GetNow();
	const double ServerNow = GameState ? GameState->GetServerWorldTimeSeconds() : LocalNow;

	// The estimate of the server clock is refined continuously. Freezing it for the duration of a spray keeps the
	// spacing between consecutive shots exact, which recoil recovery and the server's rate check depend on.
	if (!Spray.bFired || TacClock::SecondsBetween(Spray.LastShot, TacClock::FromSeconds(ShotTime + ClockOffset)) > 0.5f)
	{
		ClockOffset = HasAuthority() ? 0.0 : ServerNow - LocalNow;
	}

	FTacShotRequest Request;
	Request.ShotId = ++LocalShotId;
	Request.FireTicks = TacClock::FromSeconds(ShotTime + ClockOffset);
	Request.ViewTime = static_cast<float>(ServerNow);
	Request.Origin = QuantizeOrigin(Character->GetShotOrigin());
	Request.SetAim(Character->GetBaseAimRotation());

	const FTacShooterStance Stance = Character->GetShooterStance();
	Request.SpeedFraction = static_cast<uint8>(FMath::Clamp(FMath::CeilToInt(Stance.SpeedFraction * SpeedFractionScale), 0, 255));
	Request.Flags = (Stance.bCrouched ? FTacShotRequest::FlagCrouched : 0)
		| (Stance.bAirborne ? FTacShotRequest::FlagAirborne : 0)
		| (IsScoped() ? FTacShotRequest::FlagScoped : 0);
	return Request;
}

void ATacFirearm::FireOnce(double ShotTime)
{
	const FTacShotRequest Request = BuildRequest(ShotTime);
	if (HasAuthority())
	{
		AuthorizeShot(Request, true);
	}
	else
	{
		PredictShot(Request);
		ServerFire(Request);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Shot processing
// ---------------------------------------------------------------------------------------------------------------------

ATacFirearm::FResolvedShot ATacFirearm::ResolveShot(const FTacShotRequest& Request, const FTacShooterStance& Stance, const FVector& Origin)
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	const FTacSprayState Recovered = TacGunMath::Recover(Spray, Firearm->Recoil, Firearm->Accuracy, Firearm->Fire.GetShotInterval(), Request.FireTicks);

	FResolvedShot Shot;
	Shot.Origin = Origin;
	Shot.Stance = Stance;
	Shot.Seed = TacGunMath::MakeShotSeed(SpreadSalt, Request.ShotId);
	const float Spread = TacGunMath::ComputeSpread(Recovered, Firearm->Accuracy, Stance, Firearm->Scope.bHasScope);
	Shot.Direction = TacGunMath::ComputeShotDirection(Request.GetAim(), Recovered.Offset, Spread, Shot.Seed);

	Spray = TacGunMath::ApplyShot(Recovered, Firearm->Recoil, Firearm->Accuracy, Stance, Request.FireTicks, Shot.Seed);
	++ShotCounter;

	if (Firearm->Scope.bUnscopeAfterShot)
	{
		ScopeSuppressedUntil = GetNow() + Firearm->Fire.GetShotInterval() * 0.85;
	}
	return Shot;
}

void ATacFirearm::PredictShot(const FTacShotRequest& Request)
{
	FTacShooterStance Stance = GetCharacter()->GetShooterStance();
	Stance.SpeedFraction = Request.SpeedFraction / SpeedFractionScale;
	Stance.bScoped = (Request.Flags & FTacShotRequest::FlagScoped) != 0;

	const FResolvedShot Shot = ResolveShot(Request, Stance, Request.Origin);
	Magazine = FMath::Max(0, Magazine - 1);
	PlayShotEffects(Shot.Origin, Shot.Direction, Shot.Seed);
}

bool ATacFirearm::ServerFire_Validate(const FTacShotRequest& Request)
{
	// Only data that no honest client can ever produce disconnects the sender. Everything else is merely ignored.
	return FMath::IsFinite(Request.ViewTime) && !Request.Origin.ContainsNaN();
}

void ATacFirearm::ServerFire_Implementation(const FTacShotRequest& Request)
{
	AuthorizeShot(Request, false);
}

ETacShotRejection ATacFirearm::ValidateShot(const FTacShotRequest& Request)
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	const ATacCharacter* Character = GetCharacter();
	const double Now = GetNow();

	if (!Firearm || !Character || !Character->IsAlive() || Character->GetInventory()->GetActiveWeapon() != this)
	{
		return ETacShotRejection::NotHeld;
	}
	if (!Character->IsCombatAllowed())
	{
		return ETacShotRejection::PhaseForbids;
	}
	if (!IsReady())
	{
		return ETacShotRejection::NotReady;
	}
	if (Character->IsFireBlocked(GetTimeTolerance()))
	{
		return ETacShotRejection::Sprinting;
	}

	if (bReloading)
	{
		if (Firearm->Ammo.bShellByShell && Magazine > 0)
		{
			CancelReload();
		}
		else if (Now >= ReloadEndTime - GetTimeTolerance())
		{
			CompleteReloadStep();	// The client finished first; that is latency, not cheating.
		}
		else
		{
			return ETacShotRejection::Reloading;
		}
	}
	if (Magazine <= 0)
	{
		return ETacShotRejection::Empty;
	}

	// Absolute bounds: a client cannot pretend that its shot happened long ago or in the future.
	const double FireTime = Request.FireTicks / TacClock::TicksPerSecond;
	if (FireTime > Now + MaxShotLead || FireTime < Now - MaxShotAge)
	{
		return ETacShotRejection::BadTimestamp;
	}

	// Spacing in the client's own timeline.
	const double Interval = Firearm->Fire.GetShotInterval();
	if (Spray.bFired)
	{
		const float Elapsed = TacClock::SecondsBetween(Spray.LastShot, Request.FireTicks);
		if (Elapsed < Interval - ShotSpacingSlack)
		{
			return ETacShotRejection::TooFast;
		}
		if (Firearm->Fire.Mode == ETacFireMode::Burst)
		{
			const bool bSameBurst = Elapsed < Firearm->Fire.BurstCooldown - ShotSpacingSlack;
			if (bSameBurst && ServerBurstShots >= Firearm->Fire.BurstCount)
			{
				return ETacShotRejection::TooFast;
			}
			ServerBurstShots = bSameBurst ? ServerBurstShots + 1 : 1;
		}
	}
	else
	{
		ServerBurstShots = 1;
	}

	// Rate of arrival in the server's timeline.
	if (Now < ServerNextFireTime - ArrivalCredit)
	{
		return ETacShotRejection::TooFast;
	}
	ServerNextFireTime = FMath::Max(ServerNextFireTime, Now - ArrivalCredit) + Interval;
	return ETacShotRejection::None;
}

FTacShooterStance ATacFirearm::ValidateStance(const FTacShotRequest& Request) const
{
	const ATacCharacter* Character = GetCharacter();
	const UTacHitboxComponent* History = Character->GetHitboxes();
	const float RunSpeed = FMath::Max(Character->GetTacMovement()->GetRunSpeed(), 1.f);

	// The shot and the movement that preceded it travel separately, so the server's current velocity can lag behind what
	// the shooter saw. A claim is accepted if it matches any moment of the recent past, and never beyond that.
	FTacShooterStance Stance;
	const float LowestPlausible = History->GetMinRecentSpeed(StanceWindow) / RunSpeed - 0.05f;
	Stance.SpeedFraction = FMath::Max(Request.SpeedFraction / SpeedFractionScale, LowestPlausible);
	Stance.bAirborne = (Request.Flags & FTacShotRequest::FlagAirborne) != 0 || !History->WasRecentlyGrounded(StanceWindow);
	Stance.bCrouched = (Request.Flags & FTacShotRequest::FlagCrouched) != 0
		&& (Character->IsCrouched() || History->WasRecentlyCrouched(StanceWindow));
	Stance.bScoped = (Request.Flags & FTacShotRequest::FlagScoped) != 0
		&& ScopeLevel > 0 && GetNow() >= ScopeReadyTime - GetTimeTolerance();
	Stance.LandingPenalty = Character->GetTacMovement()->GetLandingPenalty();
	return Stance;
}

FVector ATacFirearm::ValidateOrigin(const FTacShotRequest& Request) const
{
	const ATacCharacter* Character = GetCharacter();
	const FVector ServerEye = Character->GetShotOrigin();
	const FVector Claimed = Request.Origin;

	const double Allowed = UTacProjectSettings::Get().OriginTolerance + Character->GetVelocity().Size() * 0.1;
	if (FVector::DistSquared(ServerEye, Claimed) > FMath::Square(Allowed))
	{
		return ServerEye;
	}

	// Never let a tolerated offset put the muzzle on the other side of a wall.
	FHitResult Hit;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacOriginCheck), false, Character);
	if (GetWorld()->LineTraceSingleByChannel(Hit, ServerEye, Claimed, TacCollision::Weapon, Params))
	{
		return ServerEye;
	}
	return Claimed;
}

void ATacFirearm::AuthorizeShot(const FTacShotRequest& Request, bool bTrusted)
{
	if (!bTrusted)
	{
		const ETacShotRejection Rejection = ValidateShot(Request);
		if (Rejection != ETacShotRejection::None)
		{
			++RejectedShots;
			UE_LOG(LogTacNet, Verbose, TEXT("%s: shot %d ignored, %s"), *GetNameSafe(GetCharacter()), Request.ShotId, LexRejection(Rejection));
			// Acknowledge it anyway, so the client gives the predicted round back.
			AmmoState.LastShotId = Request.ShotId;
			PublishAmmo();
			return;
		}
	}

	const UTacFirearmDefinition* Firearm = GetFirearm();
	const double Now = GetNow();

	FTacShooterStance Stance;
	FVector Origin;
	double RewindTime;
	if (bTrusted)
	{
		Stance = GetCharacter()->GetShooterStance();
		Stance.bScoped = IsScoped();
		Origin = Request.Origin;
		RewindTime = Now;
	}
	else
	{
		Stance = ValidateStance(Request);
		Origin = ValidateOrigin(Request);
		RewindTime = FMath::Clamp(static_cast<double>(Request.ViewTime), Now - UTacProjectSettings::Get().MaxLagCompensation, Now);
	}

	const FResolvedShot Shot = ResolveShot(Request, Stance, Origin);
	Magazine = FMath::Max(0, Magazine - 1);
	AmmoState.LastShotId = Request.ShotId;
	PublishAmmo();

	ApplyBulletDamage(Shot, RewindTime);
	GetCharacter()->ReportNoise(ShotNoiseRadius);

	FTacShotEffect Effect;
	Effect.Origin = Shot.Origin;
	Effect.Direction = Shot.Direction;
	Effect.Seed = Shot.Seed;
	MulticastShotEffect(Effect);
}

void ATacFirearm::ApplyBulletDamage(const FResolvedShot& Shot, double RewindTime)
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	ATacCharacter* Shooter = GetCharacter();
	const UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>();

	FTacBulletQuery Query;
	Query.World = GetWorld();
	Query.Definition = Firearm;
	Query.Start = Shot.Origin;
	Query.Shooter = Shooter;
	Query.RewindTime = RewindTime;

	// Summed per victim so a shotgun blast produces one confirmation instead of eight.
	struct FVictimSummary
	{
		float Damage = 0.f;
		ETacHitRegion Region = ETacHitRegion::None;
		bool bKilled = false;
	};
	TMap<ATacCharacter*, FVictimSummary> Victims;

	TArray<FTacBulletImpact> Impacts;
	for (int32 Pellet = 0; Pellet < Firearm->Damage.PelletCount; ++Pellet)
	{
		Query.Direction = TacGunMath::ComputePelletDirection(Shot.Direction, Firearm->Accuracy.PelletSpread, Shot.Seed, Pellet, Firearm->Damage.PelletCount);
		TacBallistics::SolveBullet(Query, Impacts);

		for (const FTacBulletImpact& Impact : Impacts)
		{
			ATacCharacter* Victim = Impact.bCharacter ? Cast<ATacCharacter>(Impact.Actor.Get()) : nullptr;
			if (!Victim)
			{
				continue;
			}

			FTacDamageInfo Info;
			Info.Damage = Impact.Damage;
			Info.ArmorPenetration = Firearm->Damage.ArmorPenetration;
			Info.Region = Impact.Region;
			Info.Instigator = Shooter->GetController();
			Info.Source = Firearm;
			Info.Origin = Shot.Origin;
			Info.bThroughWall = Impact.bThroughWall;
			Info.bThroughSmoke = Smoke && Smoke->IsSegmentObscured(Shot.Origin, Impact.Point);

			const FTacDamageResult Result = Victim->ReceiveDamage(Info, Impact.Point);
			if (Result.HealthLost > 0.f)
			{
				FVictimSummary& Summary = Victims.FindOrAdd(Victim);
				Summary.Damage += Result.HealthLost;
				Summary.bKilled |= Result.bKilled;
				if (Summary.Region != ETacHitRegion::Head)
				{
					Summary.Region = Impact.Region;
				}
			}
		}
	}

	if (ATacPlayerController* Controller = Shooter->GetController<ATacPlayerController>())
	{
		for (const TPair<ATacCharacter*, FVictimSummary>& Entry : Victims)
		{
			if (!Shooter->IsFriendly(Entry.Key))
			{
				Controller->ClientConfirmHit(Entry.Value.Region, Entry.Value.bKilled);
			}
		}
	}
}

void ATacFirearm::MulticastShotEffect_Implementation(const FTacShotEffect& Effect)
{
	if (GetNetMode() == NM_DedicatedServer || !GetFirearm())
	{
		return;
	}
	if (IsLocallyControlled() && !HasAuthority())
	{
		return;		// Already predicted.
	}

	if (!HasAuthority())
	{
		// Track the spray of remote players too: a spectator looking through their eyes sees the same recoil.
		const UTacFirearmDefinition* Firearm = GetFirearm();
		const FTacTicks Now = TacClock::FromSeconds(GetNow());
		const FTacSprayState Recovered = TacGunMath::Recover(Spray, Firearm->Recoil, Firearm->Accuracy, Firearm->Fire.GetShotInterval(), Now);
		Spray = TacGunMath::ApplyShot(Recovered, Firearm->Recoil, Firearm->Accuracy, FTacShooterStance(), Now, Effect.Seed);
		++ShotCounter;
	}
	PlayShotEffects(Effect.Origin, Effect.Direction, Effect.Seed);
}

void ATacFirearm::PlayShotEffects(const FVector& Origin, const FVector& Direction, uint32 Seed)
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	ATacCharacter* Character = GetCharacter();
	if (!Firearm || !Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	Character->NotifyWeaponFired();
	PlayWeaponSound(Firearm->Presentation.FireSound);

	UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>();
	if (!Effects)
	{
		return;
	}
	if (!Character->IsLocallyViewed())
	{
		Effects->PlayDistantShot(*Firearm, Origin);
		Effects->PlayFlyby(Origin, Direction);
	}

	const FVector Muzzle = GetMuzzleLocation();
	Effects->PlayMuzzleFlash(*Firearm, *(Character->IsLocallyViewed() ? GetViewMesh() : GetWorldMesh()), Character->IsLocallyViewed());

	FTacBulletQuery Query;
	Query.World = GetWorld();
	Query.Definition = Firearm;
	Query.Start = Origin;
	Query.Shooter = Character;

	TArray<FTacBulletImpact> Impacts;
	for (int32 Pellet = 0; Pellet < Firearm->Damage.PelletCount; ++Pellet)
	{
		Query.Direction = TacGunMath::ComputePelletDirection(Direction, Firearm->Accuracy.PelletSpread, Seed, Pellet, Firearm->Damage.PelletCount);
		const FVector End = TacBallistics::SolveBullet(Query, Impacts);
		Effects->PlayTracer(Muzzle, End, Pellet == 0);
		for (const FTacBulletImpact& Impact : Impacts)
		{
			Effects->PlayImpact(Impact, Query.Direction);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Reload
// ---------------------------------------------------------------------------------------------------------------------

bool ATacFirearm::CanReload() const
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	const ATacCharacter* Character = GetCharacter();
	return Firearm && Character && Character->IsAlive() && IsReady() && !bReloading && BurstRemaining == 0
		&& Magazine < Firearm->Ammo.MagazineSize && Reserve > 0;
}

void ATacFirearm::RequestReload()
{
	if (!CanReload())
	{
		return;
	}
	BeginReload();
	if (!HasAuthority())
	{
		ServerReload();
	}
}

void ATacFirearm::ServerReload_Implementation()
{
	if (CanReload())
	{
		BeginReload();
	}
	else if (!bReloading)
	{
		ClientReloadRefused();
	}
}

void ATacFirearm::ClientReloadRefused_Implementation()
{
	CancelReload();
	ReloadSerial = AmmoState.ReloadSerial;
	OnRep_AmmoState();
}

void ATacFirearm::BeginReload()
{
	const FTacAmmoProfile& Ammo = GetFirearm()->Ammo;
	const float Duration = Ammo.bShellByShell ? Ammo.ShellInsertTime : (Magazine > 0 ? Ammo.ReloadTime : Ammo.EmptyReloadTime);

	bReloading = true;
	bTriggerHeld = false;
	ReloadStartTime = GetNow();
	ReloadEndTime = ReloadStartTime + Duration;
	SetScopeLevel(0);

	if (HasAuthority())
	{
		++ReloadEffectCounter;
	}
	if (ATacCharacter* Character = GetCharacter())
	{
		Character->NotifyReload(Duration);
	}
	UpdateTickEnabled();
}

void ATacFirearm::UpdateReload()
{
	if (!bReloading)
	{
		return;
	}

	const double Now = GetNow();
	const double Previous = Now - GetWorld()->GetDeltaSeconds();
	const double Duration = FMath::Max(ReloadEndTime - ReloadStartTime, 0.01);
	const auto Crossed = [this, Now, Previous, Duration](float Point)
	{
		const double Moment = ReloadStartTime + Duration * Point;
		return Previous < Moment && Now >= Moment;
	};

	const FTacWeaponPresentation& Presentation = Definition->Presentation;
	if (GetFirearm()->Ammo.bShellByShell)
	{
		if (Crossed(ReloadInPoint))
		{
			PlayWeaponSound(Presentation.ReloadInSound, 0.8f);
		}
	}
	else if (Crossed(ReloadOutPoint))
	{
		PlayWeaponSound(Presentation.ReloadOutSound, 0.8f);
	}
	else if (Crossed(ReloadInPoint))
	{
		PlayWeaponSound(Presentation.ReloadInSound, 0.8f);
	}
	else if (Crossed(ReloadChargePoint))
	{
		PlayWeaponSound(Presentation.ReloadChargeSound, 0.8f);
	}

	if (Now >= ReloadEndTime)
	{
		CompleteReloadStep();
	}
}

void ATacFirearm::CompleteReloadStep()
{
	const FTacAmmoProfile& Ammo = GetFirearm()->Ammo;
	bool bContinue = false;

	// Observers only play the animation; they do not know how much ammunition is left.
	if (HasAuthority() || IsLocallyControlled())
	{
		const int32 Wanted = Ammo.bShellByShell ? 1 : Ammo.MagazineSize - Magazine;
		const int32 Moved = FMath::Clamp(Wanted, 0, Reserve);
		Magazine += Moved;
		Reserve -= Moved;
		++ReloadSerial;
		bContinue = Ammo.bShellByShell && Magazine < Ammo.MagazineSize && Reserve > 0;
	}

	if (bContinue)
	{
		// Chain from the scheduled time instead of the current frame, so client and server stay in step.
		ReloadStartTime = ReloadEndTime;
		ReloadEndTime += Ammo.ShellInsertTime;
		if (HasAuthority())
		{
			++ReloadEffectCounter;
		}
		GetCharacter()->NotifyReload(Ammo.ShellInsertTime);
	}
	else
	{
		bReloading = false;
		NextFireTime = FMath::Max(NextFireTime, GetNow());
	}

	if (HasAuthority())
	{
		PublishAmmo();
		ForceNetUpdate();
	}
	UpdateTickEnabled();
}

void ATacFirearm::CancelReload()
{
	if (bReloading)
	{
		bReloading = false;
		if (ATacCharacter* Character = GetCharacter())
		{
			Character->NotifyReloadCancelled();
		}
	}
}

void ATacFirearm::OnRep_ReloadEffect()
{
	// Initial replication of an old counter must not trigger an animation.
	if (HasActorBegunPlay() && bEquipped && GetFirearm())
	{
		BeginReload();
	}
}

float ATacFirearm::GetReloadAlpha() const
{
	return bReloading ? FMath::Clamp(static_cast<float>((GetNow() - ReloadStartTime) / FMath::Max(ReloadEndTime - ReloadStartTime, 0.01)), 0.f, 1.f) : 0.f;
}

// ---------------------------------------------------------------------------------------------------------------------
// Scope
// ---------------------------------------------------------------------------------------------------------------------

void ATacFirearm::StartAltFire()
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	if (!Firearm || !Firearm->Scope.bHasScope || !IsReady() || bReloading || GetCharacter()->IsFireBlocked())
	{
		return;
	}
	const int32 NextLevel = (ScopeLevel + 1) % (Firearm->Scope.ZoomLevels.Num() + 1);
	SetScopeLevel(NextLevel);
	if (!HasAuthority())
	{
		ServerSetScopeLevel(static_cast<uint8>(NextLevel));
	}
}

void ATacFirearm::ServerSetScopeLevel_Implementation(uint8 Level)
{
	if (IsReady() && !bReloading)
	{
		SetScopeLevel(Level);
	}
}

void ATacFirearm::SetScopeLevel(int32 Level)
{
	const FTacScopeProfile& Scope = GetFirearm()->Scope;
	Level = Scope.bHasScope ? FMath::Clamp(Level, 0, Scope.ZoomLevels.Num()) : 0;
	if (ScopeLevel == 0 && Level > 0)
	{
		ScopeReadyTime = GetNow() + Scope.ScopeInTime;
	}
	ScopeLevel = Level;
}

bool ATacFirearm::IsScoped() const
{
	const double Now = GetNow();
	return ScopeLevel > 0 && Now >= ScopeReadyTime && Now >= ScopeSuppressedUntil;
}

float ATacFirearm::GetZoomFactor() const
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	if (!Firearm || ScopeLevel <= 0 || GetNow() < ScopeSuppressedUntil || !Firearm->Scope.ZoomLevels.IsValidIndex(ScopeLevel - 1))
	{
		return 1.f;
	}
	return FMath::Max(1.f, Firearm->Scope.ZoomLevels[ScopeLevel - 1]);
}

bool ATacFirearm::HasFullScopeOverlay() const
{
	return GetFirearm() && GetFirearm()->Scope.bFullOverlay && IsScoped();
}

float ATacFirearm::GetMoveSpeedScale() const
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	return Super::GetMoveSpeedScale() * (Firearm && ScopeLevel > 0 ? Firearm->Scope.ScopedMoveSpeedScale : 1.f);
}

// ---------------------------------------------------------------------------------------------------------------------
// State queries and ammunition
// ---------------------------------------------------------------------------------------------------------------------

FTacSprayState ATacFirearm::GetCurrentSpray() const
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	if (!Firearm)
	{
		return FTacSprayState();
	}
	return TacGunMath::Recover(Spray, Firearm->Recoil, Firearm->Accuracy, Firearm->Fire.GetShotInterval(), TacClock::FromSeconds(GetNow() + ClockOffset));
}

float ATacFirearm::GetCurrentSpread() const
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	const ATacCharacter* Character = GetCharacter();
	if (!Firearm || !Character)
	{
		return 0.f;
	}
	FTacShooterStance Stance = Character->GetShooterStance();
	Stance.bScoped = IsScoped();
	return TacGunMath::ComputeSpread(GetCurrentSpray(), Firearm->Accuracy, Stance, Firearm->Scope.bHasScope) + Firearm->Accuracy.PelletSpread;
}

void ATacFirearm::Refill()
{
	if (const UTacFirearmDefinition* Firearm = GetFirearm())
	{
		SetAmmo(Firearm->Ammo.MagazineSize, Firearm->Ammo.ReserveAmmo);
	}
}

void ATacFirearm::SetAmmo(int32 InMagazine, int32 InReserve)
{
	const UTacFirearmDefinition* Firearm = GetFirearm();
	Magazine = FMath::Clamp(InMagazine, 0, Firearm ? Firearm->Ammo.MagazineSize : 255);
	Reserve = FMath::Max(0, InReserve);
	PublishAmmo();
}

void ATacFirearm::PublishAmmo()
{
	AmmoState.Magazine = static_cast<uint8>(FMath::Clamp(Magazine, 0, 255));
	AmmoState.Reserve = static_cast<uint16>(FMath::Clamp(Reserve, 0, 65535));
	AmmoState.ReloadSerial = ReloadSerial;
}

void ATacFirearm::OnRep_AmmoState()
{
	// A reload predicted here but not yet completed on the server: the update describes the past, skip it.
	if (static_cast<int8>(ReloadSerial - AmmoState.ReloadSerial) > 0)
	{
		return;
	}
	ReloadSerial = AmmoState.ReloadSerial;

	const uint16 ShotsInFlight = static_cast<uint16>(LocalShotId - AmmoState.LastShotId);
	Magazine = FMath::Max(0, static_cast<int32>(AmmoState.Magazine) - static_cast<int32>(ShotsInFlight));
	Reserve = AmmoState.Reserve;
}
