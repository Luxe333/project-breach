#include "Weapons/TacGunMath.h"

namespace
{
	/** Armour lost per point of damage it absorbs. */
	constexpr float ArmorWearRatio = 0.5f;

	/** Recovery may not start while the trigger is simply held, so the automatic delay is a bit over one shot interval. */
	constexpr float AutoRecoveryDelayScale = 1.25f;

	/** SplitMix-style integer hash. Good distribution and identical on every platform, unlike FRandomStream's LCG low bits. */
	uint32 HashMix(uint32 X)
	{
		X += 0x9E3779B9u;
		X = (X ^ (X >> 16)) * 0x85EBCA6Bu;
		X = (X ^ (X >> 13)) * 0xC2B2AE35u;
		return X ^ (X >> 16);
	}

	/** Uniform value in [0, 1) for one channel of a shot seed. */
	float SeededUnit(uint32 Seed, uint32 Channel)
	{
		return static_cast<float>(HashMix(Seed ^ HashMix(Channel)) >> 8) * (1.f / 16777216.f);
	}

	/** Rotates a direction by a polar offset (degrees off axis, radians around it). */
	FVector DeviateDirection(const FVector& Direction, float AngleDegrees, float RollRadians)
	{
		FVector Right, Up;
		Direction.FindBestAxisVectors(Right, Up);
		const double Radius = FMath::Tan(FMath::DegreesToRadians(static_cast<double>(AngleDegrees)));
		return (Direction + (Right * FMath::Cos(RollRadians) + Up * FMath::Sin(RollRadians)) * Radius).GetSafeNormal();
	}
}

FTacSprayState TacGunMath::Recover(const FTacSprayState& State, const FTacRecoilProfile& Recoil,
	const FTacAccuracyProfile& Accuracy, float ShotInterval, FTacTicks Now)
{
	if (!State.bFired)
	{
		return State;
	}

	const float Delay = Recoil.RecoveryDelay > 0.f ? Recoil.RecoveryDelay : ShotInterval * AutoRecoveryDelayScale;
	const float RecoveryTime = TacClock::SecondsBetween(State.LastShot, Now) - Delay;
	if (RecoveryTime <= 0.f)
	{
		return State;
	}

	FTacSprayState Result = State;
	Result.Offset *= FMath::Exp(-Recoil.RecoveryRate * RecoveryTime);
	Result.Bloom *= FMath::Exp(-Accuracy.BloomRecoveryRate * RecoveryTime);
	Result.SprayIndex = FMath::Max(0.f, State.SprayIndex - Recoil.SprayRecoveryRate * RecoveryTime);

	// Snap to rest so that "fully recovered" is an exact state and the first-shot bonus is reliable.
	if (Result.SprayIndex <= 0.f && Result.Offset.SizeSquared() < FMath::Square(0.02f) && Result.Bloom < 0.01f)
	{
		Result.Reset();
	}
	return Result;
}

FVector2f TacGunMath::SamplePattern(const FTacRecoilProfile& Recoil, float SprayIndex)
{
	const int32 Count = Recoil.Pattern.Num();
	if (Count == 0)
	{
		return FVector2f::ZeroVector;
	}

	const auto Entry = [&Recoil, Count](int32 Index) -> FVector2f
	{
		if (Index >= Count)
		{
			// Cycle through the tail of the pattern: long sprays sway instead of climbing forever.
			const int32 LoopStart = FMath::Clamp(Recoil.LoopStart, 0, Count - 1);
			const int32 LoopLength = Count - LoopStart;
			Index = LoopStart + (Index - LoopStart) % LoopLength;
		}
		return FVector2f(Recoil.Pattern[Index]);
	};

	const int32 Lower = FMath::Max(0, FMath::FloorToInt(SprayIndex));
	const float Alpha = FMath::Clamp(SprayIndex - static_cast<float>(Lower), 0.f, 1.f);
	return FMath::Lerp(Entry(Lower), Entry(Lower + 1), Alpha) * Recoil.PatternScale;
}

FTacSprayState TacGunMath::ApplyShot(const FTacSprayState& Recovered, const FTacRecoilProfile& Recoil,
	const FTacAccuracyProfile& Accuracy, const FTacShooterStance& Stance, FTacTicks Now, uint32 Seed)
{
	FTacSprayState Result = Recovered;

	// The kick is the step between two pattern entries rather than the entry itself. A spray resumed half way through
	// recovery therefore continues smoothly from wherever the aim currently is.
	FVector2f Step = SamplePattern(Recoil, Recovered.SprayIndex + 1.f) - SamplePattern(Recoil, Recovered.SprayIndex);

	if (Recoil.PatternJitter > 0.f)
	{
		const float Magnitude = Step.Size() * Recoil.PatternJitter;
		Step.X += (SeededUnit(Seed, 11) * 2.f - 1.f) * Magnitude;
		Step.Y += (SeededUnit(Seed, 12) * 2.f - 1.f) * Magnitude;
	}

	float Scale = 1.f;
	if (Stance.bCrouched && !Stance.bAirborne)
	{
		Scale *= Recoil.CrouchScale;
	}
	if (Stance.bScoped)
	{
		Scale *= Recoil.ScopedScale;
	}

	Result.Offset += Step * Scale;
	Result.SprayIndex += 1.f;
	Result.Bloom = FMath::Min(Accuracy.MaxBloom, Recovered.Bloom + Accuracy.BloomPerShot);
	Result.LastShot = Now;
	Result.bFired = true;
	return Result;
}

float TacGunMath::ComputeSpread(const FTacSprayState& Recovered, const FTacAccuracyProfile& Accuracy,
	const FTacShooterStance& Stance, bool bWeaponHasScope)
{
	const bool bFirstShot = !Recovered.bFired;
	float Spread = (bFirstShot ? Accuracy.FirstShotSpread : Accuracy.StandingSpread) + Recovered.Bloom;

	if (Stance.bCrouched && !Stance.bAirborne)
	{
		Spread *= Accuracy.CrouchScale;
	}

	// Penalties are added after the crouch bonus, so crouching can never be used to cancel running or jumping.
	const float Steady = Accuracy.SteadySpeedFraction;
	const float MoveAlpha = FMath::Clamp((Stance.SpeedFraction - Steady) / FMath::Max(1.f - Steady, KINDA_SMALL_NUMBER), 0.f, 1.f);
	Spread += Accuracy.MovingSpread * MoveAlpha;
	Spread += Accuracy.LandingSpread * FMath::Clamp(Stance.LandingPenalty, 0.f, 1.f);

	if (Stance.bAirborne)
	{
		Spread += Accuracy.AirborneSpread;
	}
	if (bWeaponHasScope && !Stance.bScoped)
	{
		Spread += Accuracy.UnscopedSpread;
	}
	return Spread;
}

FVector TacGunMath::ComputeShotDirection(const FRotator& Aim, const FVector2f& RecoilOffset, float SpreadDegrees, uint32 Seed)
{
	FRotator Deviated = Aim;
	Deviated.Pitch = FMath::ClampAngle(Aim.Pitch + RecoilOffset.Y, -89.9, 89.9);
	Deviated.Yaw = Aim.Yaw + RecoilOffset.X;
	const FVector Direction = Deviated.Vector();

	if (SpreadDegrees <= 0.f)
	{
		return Direction;
	}

	// The 0.7 exponent sits between a uniform disc (0.5) and a linear radius (1): shots favour the centre slightly,
	// which makes a well controlled spray feel fair without hiding the cone.
	const float Radius = SpreadDegrees * FMath::Pow(SeededUnit(Seed, 1), 0.7f);
	return DeviateDirection(Direction, Radius, SeededUnit(Seed, 2) * UE_TWO_PI);
}

FVector TacGunMath::ComputePelletDirection(const FVector& ShellDirection, float PelletSpreadDegrees, uint32 Seed, int32 PelletIndex, int32 PelletCount)
{
	if (PelletCount <= 1 || PelletSpreadDegrees <= 0.f)
	{
		return ShellDirection;
	}

	// One centre pellet, the rest on a jittered ring pattern. Even coverage keeps shotgun duels consistent.
	if (PelletIndex == 0)
	{
		return ShellDirection;
	}
	const int32 RingCount = PelletCount - 1;
	const bool bInnerRing = (PelletIndex % 2) == 0;
	const float RadiusScale = bInnerRing ? 0.5f : 0.95f;
	const float Jitter = 0.8f + 0.4f * SeededUnit(Seed, 100 + PelletIndex);
	const float Roll = UE_TWO_PI * (static_cast<float>(PelletIndex - 1) / RingCount) + SeededUnit(Seed, 3) * UE_TWO_PI;
	return DeviateDirection(ShellDirection, PelletSpreadDegrees * RadiusScale * Jitter, Roll);
}

uint32 TacGunMath::MakeShotSeed(uint32 WeaponSalt, uint16 ShotId)
{
	return HashMix(WeaponSalt ^ (static_cast<uint32>(ShotId) * 0x01000193u));
}

float TacGunMath::GetRegionMultiplier(const FTacDamageProfile& Damage, ETacHitRegion Region)
{
	switch (Region)
	{
	case ETacHitRegion::Head:		return Damage.HeadMultiplier;
	case ETacHitRegion::Abdomen:	return Damage.AbdomenMultiplier;
	case ETacHitRegion::Arm:		return Damage.ArmMultiplier;
	case ETacHitRegion::Leg:		return Damage.LegMultiplier;
	default:						return 1.f;
	}
}

float TacGunMath::GetRangeFactor(const FTacDamageProfile& Damage, float Distance)
{
	const float Excess = FMath::Max(0.f, Distance - Damage.FalloffStart);
	return FMath::Pow(FMath::Clamp(Damage.RangeRetention, 0.f, 1.f), Excess / 1000.f);
}

TacGunMath::FArmorResult TacGunMath::ResolveArmor(float Damage, float ArmorPenetration, float CurrentArmor)
{
	FArmorResult Result;
	if (CurrentArmor <= 0.f)
	{
		Result.HealthDamage = Damage;
		return Result;
	}

	const float Absorbed = Damage * (1.f - FMath::Clamp(ArmorPenetration, 0.f, 1.f));
	const float Wear = Absorbed * ArmorWearRatio;
	if (Wear > CurrentArmor)
	{
		// The vest gives out part way through: only the portion it could still absorb is removed.
		Result.ArmorDamage = CurrentArmor;
		Result.HealthDamage = Damage - CurrentArmor / ArmorWearRatio;
	}
	else
	{
		Result.ArmorDamage = Wear;
		Result.HealthDamage = Damage - Absorbed;
	}
	return Result;
}

bool TacGunMath::IsRegionArmored(ETacHitRegion Region, bool bHasVest, bool bHasHelmet)
{
	switch (Region)
	{
	case ETacHitRegion::Head:
		return bHasHelmet;
	case ETacHitRegion::Chest:
	case ETacHitRegion::Abdomen:
	case ETacHitRegion::Arm:
		return bHasVest;
	default:
		return false;	// Legs are always exposed: low aim stays a valid choice against armour.
	}
}
