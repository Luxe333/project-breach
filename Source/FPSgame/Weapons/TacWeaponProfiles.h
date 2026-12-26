#pragma once

#include "CoreMinimal.h"
#include "TacWeaponProfiles.generated.h"

/**
 * Plain tunable structs that make up a firearm. They contain no behaviour: the maths that consumes them lives in
 * TacGunMath, so both can be unit tested without a world.
 */

UENUM(BlueprintType)
enum class ETacFireMode : uint8
{
	SemiAuto,
	Automatic,
	Burst
};

USTRUCT(BlueprintType)
struct FTacFireProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fire")
	ETacFireMode Mode = ETacFireMode::Automatic;

	/** Cyclic rate. For bursts this is the rate inside the burst. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fire", meta = (ClampMin = "20", ClampMax = "1800"))
	float RoundsPerMinute = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fire", meta = (ClampMin = "1", EditCondition = "Mode == ETacFireMode::Burst"))
	int32 BurstCount = 3;

	/** Pause between the last round of a burst and the first round of the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fire", meta = (EditCondition = "Mode == ETacFireMode::Burst"))
	float BurstCooldown = 0.28f;

	float GetShotInterval() const { return 60.f / FMath::Max(RoundsPerMinute, 1.f); }
};

USTRUCT(BlueprintType)
struct FTacDamageProfile
{
	GENERATED_BODY()

	/** Damage of one pellet to an unarmoured chest at point-blank range. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float BaseDamage = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float HeadMultiplier = 3.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float AbdomenMultiplier = 1.15f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float ArmMultiplier = 0.9f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage")
	float LegMultiplier = 0.75f;

	/** Share of damage that ignores armour. 1 = armour is useless against this weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "0", ClampMax = "1"))
	float ArmorPenetration = 0.7f;

	/** Damage kept for every 10 m travelled past FalloffStart. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (ClampMin = "0", ClampMax = "1"))
	float RangeRetention = 0.96f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (Units = "cm"))
	float FalloffStart = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Range", meta = (Units = "cm"))
	float MaxRange = 20000.f;

	/** Centimetres of reference material (concrete) one round can pass through in total. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Penetration", meta = (Units = "cm"))
	float PenetrationDepth = 25.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Damage", meta = (ClampMin = "1", ClampMax = "16"))
	int32 PelletCount = 1;
};

/** Accuracy deviation: the random cone. Every value is a half-angle in degrees. */
USTRUCT(BlueprintType)
struct FTacAccuracyProfile
{
	GENERATED_BODY()

	/** Cone of a fully recovered first shot. Smaller than StandingSpread on weapons that reward tapping. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float FirstShotSpread = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float StandingSpread = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy", meta = (ClampMin = "0", ClampMax = "1"))
	float CrouchScale = 0.75f;

	/** Added at full running speed. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float MovingSpread = 3.f;

	/** Speed fraction under which movement costs nothing, so a disciplined stop is rewarded immediately. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy", meta = (ClampMin = "0", ClampMax = "0.95"))
	float SteadySpeedFraction = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float AirborneSpread = 8.f;

	/** Added right after a hard landing, fading with the movement component's landing penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float LandingSpread = 2.5f;

	/** Sustained-fire bloom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float BloomPerShot = 0.05f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float MaxBloom = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy", meta = (ToolTip = "Exponential recovery rate per second."))
	float BloomRecoveryRate = 7.f;

	/** Added while a scoped weapon is fired without its optic. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float UnscopedSpread = 0.f;

	/** Fixed cone shared by the pellets of a shotgun shell, on top of the aim cone. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Accuracy")
	float PelletSpread = 0.f;
};

/** Visual camera recoil. Never influences where bullets go. */
USTRUCT(BlueprintType)
struct FTacCameraRecoil
{
	GENERATED_BODY()

	/** Share of the true aim recoil the camera shows. Below 1 the player has to learn the pattern, not chase the dot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera", meta = (ClampMin = "0", ClampMax = "1"))
	float FollowFraction = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float FollowSpeed = 26.f;

	/** Per-shot jolt in degrees that springs straight back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float KickPitch = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float KickRoll = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float KickRecovery = 16.f;
};

/** Weapon animation recoil: a spring applied to the first-person arms. Purely cosmetic. */
USTRUCT(BlueprintType)
struct FTacViewmodelRecoil
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel", meta = (Units = "cm"))
	float KickBack = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel", meta = (Units = "cm"))
	float KickUp = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel", meta = (Units = "deg"))
	float PitchUp = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel", meta = (Units = "deg"))
	float YawJitter = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel", meta = (Units = "deg"))
	float RollJitter = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel")
	float Stiffness = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Viewmodel")
	float Damping = 22.f;
};

/**
 * Actual shot direction. Pattern is authored as cumulative aim offsets: entry N is where round N of a held spray
 * lands relative to the crosshair (X = degrees right, Y = degrees up). Entry 0 should be zero.
 */
USTRUCT(BlueprintType)
struct FTacRecoilProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	TArray<FVector2D> Pattern;

	/** Sprays longer than the pattern keep cycling through the entries from this index on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil", meta = (ClampMin = "0"))
	int32 LoopStart = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float PatternScale = 1.f;

	/** Seeded variation of each step, as a share of the step. Keep small: the pattern must stay learnable. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil", meta = (ClampMin = "0", ClampMax = "0.5"))
	float PatternJitter = 0.05f;

	/** Seconds after a shot before recovery begins. 0 = slightly longer than the shot interval. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil", meta = (Units = "s"))
	float RecoveryDelay = 0.f;

	/** Exponential rate at which the aim offset returns to centre. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float RecoveryRate = 9.f;

	/** Pattern entries rewound per second. Decides how soon a burst can start from the beginning again. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float SprayRecoveryRate = 16.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float CrouchScale = 0.88f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	float ScopedScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	FTacCameraRecoil Camera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Recoil")
	FTacViewmodelRecoil Viewmodel;
};

USTRUCT(BlueprintType)
struct FTacAmmoProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo", meta = (ClampMin = "1"))
	int32 MagazineSize = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ammo", meta = (ClampMin = "0"))
	int32 ReserveAmmo = 90;

	/** Reload with a round still chambered. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reload", meta = (Units = "s"))
	float ReloadTime = 2.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reload", meta = (Units = "s"))
	float EmptyReloadTime = 2.8f;

	/** Tube-fed weapons insert single shells and can be interrupted by firing. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reload")
	bool bShellByShell = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Reload", meta = (Units = "s", EditCondition = "bShellByShell"))
	float ShellInsertTime = 0.52f;
};

USTRUCT(BlueprintType)
struct FTacScopeProfile
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope")
	bool bHasScope = false;

	/** Magnification steps cycled by alt-fire. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope", meta = (EditCondition = "bHasScope"))
	TArray<float> ZoomLevels;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope", meta = (Units = "s"))
	float ScopeInTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope")
	float ScopedMoveSpeedScale = 0.6f;

	/** Full-screen optic overlay (precision rifles) instead of a plain zoom (tactical rifle). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope")
	bool bFullOverlay = false;

	/** Bolt-action rifles drop out of the optic while the action is cycled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Scope")
	bool bUnscopeAfterShot = false;
};
