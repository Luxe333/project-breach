#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "Weapons/TacWeaponProfiles.h"

/**
 * Deterministic gun maths.
 *
 * The owning client and the server run exactly these functions on exactly the same quantised inputs, so a predicted
 * tracer and the authoritative bullet agree without the client ever telling the server what it hit.
 * Everything here is a pure function of its arguments.
 */

/** Weapon clock. Integer tenths of a millisecond, so both machines work on identical values. */
using FTacTicks = uint32;

namespace TacClock
{
	constexpr double TicksPerSecond = 10000.0;

	FORCEINLINE FTacTicks FromSeconds(double Seconds) { return static_cast<FTacTicks>(FMath::Max(0.0, Seconds) * TicksPerSecond + 0.5); }

	/** Signed so that small clock disagreements do not wrap around to days. */
	FORCEINLINE float SecondsBetween(FTacTicks Earlier, FTacTicks Later)
	{
		return static_cast<float>(static_cast<double>(static_cast<int64>(Later) - static_cast<int64>(Earlier)) / TicksPerSecond);
	}
}

/** What the shooter's body was doing at the moment of the shot. */
struct FTacShooterStance
{
	float SpeedFraction = 0.f;		// 0 = still, 1 = full running speed
	float LandingPenalty = 0.f;		// 0..1, set by the movement component after a hard landing
	bool bCrouched = false;
	bool bAirborne = false;
	bool bScoped = false;
};

/** Spray state as it was immediately after the last shot. Recovery is evaluated lazily, never ticked. */
struct FTacSprayState
{
	FVector2f Offset = FVector2f::ZeroVector;	// degrees, X = right, Y = up
	float SprayIndex = 0.f;						// fractional position in the pattern
	float Bloom = 0.f;							// degrees
	FTacTicks LastShot = 0;
	bool bFired = false;

	void Reset() { *this = FTacSprayState(); }
};

namespace TacGunMath
{
	/** Spray state after recovering from the last shot until Now. Does not modify the input. */
	FPSGAME_API FTacSprayState Recover(const FTacSprayState& State, const FTacRecoilProfile& Recoil,
		const FTacAccuracyProfile& Accuracy, float ShotInterval, FTacTicks Now);

	/** Cumulative pattern offset for a (possibly fractional or past-the-end) spray index. */
	FPSGAME_API FVector2f SamplePattern(const FTacRecoilProfile& Recoil, float SprayIndex);

	/** Kick applied on top of an already recovered state. Returns the state to store. */
	FPSGAME_API FTacSprayState ApplyShot(const FTacSprayState& Recovered, const FTacRecoilProfile& Recoil,
		const FTacAccuracyProfile& Accuracy, const FTacShooterStance& Stance, FTacTicks Now, uint32 Seed);

	/** Half-angle of the random cone for a shot fired from this state. */
	FPSGAME_API float ComputeSpread(const FTacSprayState& Recovered, const FTacAccuracyProfile& Accuracy,
		const FTacShooterStance& Stance, bool bWeaponHasScope);

	/** Final direction: aim, plus recoil offset, plus a seeded point inside the cone. */
	FPSGAME_API FVector ComputeShotDirection(const FRotator& Aim, const FVector2f& RecoilOffset, float SpreadDegrees, uint32 Seed);

	/** Pellet direction around an already deviated shell direction. */
	FPSGAME_API FVector ComputePelletDirection(const FVector& ShellDirection, float PelletSpreadDegrees, uint32 Seed, int32 PelletIndex, int32 PelletCount);

	/** Per-shot seed. Salt is chosen by the server for every weapon instance and only sent to its owner. */
	FPSGAME_API uint32 MakeShotSeed(uint32 WeaponSalt, uint16 ShotId);

	FPSGAME_API float GetRegionMultiplier(const FTacDamageProfile& Damage, ETacHitRegion Region);

	/** Range falloff for a distance in centimetres. */
	FPSGAME_API float GetRangeFactor(const FTacDamageProfile& Damage, float Distance);

	struct FArmorResult
	{
		float HealthDamage = 0.f;
		float ArmorDamage = 0.f;
	};

	/** Splits damage between health and armour. ArmorPenetration is the share of damage that ignores armour. */
	FPSGAME_API FArmorResult ResolveArmor(float Damage, float ArmorPenetration, float CurrentArmor);

	/** True if the region is covered by the given equipment. */
	FPSGAME_API bool IsRegionArmored(ETacHitRegion Region, bool bHasVest, bool bHasHelmet);
}
