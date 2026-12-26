#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TacMovementConfig.generated.h"

/** Movement balance. Applied on both client and server, so every value must be identical on both. */
UCLASS(BlueprintType)
class FPSGAME_API UTacMovementConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	/** Default gait. Loud. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed", meta = (Units = "cm/s"))
	float RunSpeed = 560.f;

	/** Modifier key. Silent, and slow enough to stay fairly accurate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float WalkSpeedScale = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float CrouchSpeedScale = 0.36f;

	/**
	 * Sprint lowers the weapon: it buys rotation time at the price of being unable to shoot, which keeps it a
	 * positional tool rather than a way to fight.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Speed")
	float SprintSpeedScale = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (Units = "cm/s^2"))
	float Acceleration = 4200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground")
	float GroundFriction = 8.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (Units = "cm/s^2"))
	float BrakingDeceleration = 2400.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (Units = "cm/s"))
	float JumpVelocity = 430.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air")
	float GravityScale = 1.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0", ClampMax = "1"))
	float AirControl = 0.18f;

	/**
	 * Air strafing: in the air, input only adds speed along the wish direction up to AirStrafeSpeed. Turning the view
	 * smoothly while holding a strafe key keeps the wish direction ahead of the velocity, so speed builds up and the
	 * path curves. Off = plain air control.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air")
	bool bAirStrafing = true;

	/** Speed the input may add along its own direction. Small, so strafing curves the path instead of steering it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (Units = "cm/s", EditCondition = "bAirStrafing"))
	float AirStrafeSpeed = 60.f;

	/** How quickly that speed is reached, in multiples of the running speed per second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (EditCondition = "bAirStrafing"))
	float AirAcceleration = 12.f;

	/** Ceiling for speed gained in the air, relative to running speed with the current weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "1", EditCondition = "bAirStrafing"))
	float MaxAirSpeedScale = 1.45f;

	/**
	 * Bunny hopping: a jump pressed this long before touching the ground is carried out on landing, and that landing
	 * keeps its speed: no ground friction, no landing penalty. 0 switches chained hops off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (Units = "s", ClampMin = "0", ClampMax = "0.3"))
	float JumpBufferTime = 0.1f;

	/** Share of the landing penalty that still applies to a landing that hops straight on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air", meta = (ClampMin = "0", ClampMax = "1"))
	float HopLandingPenalty = 0.f;

	/** Fall speed at which landing starts to slow the player down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (Units = "cm/s"))
	float LandingPenaltyMinSpeed = 300.f;

	/** Fall speed that produces the full penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (Units = "cm/s"))
	float LandingPenaltyMaxSpeed = 1000.f;

	/** Speed lost at full penalty. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (ClampMin = "0", ClampMax = "0.95"))
	float LandingSlow = 0.55f;

	/** Jump height lost at full penalty after a hard landing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (ClampMin = "0", ClampMax = "0.95"))
	float LandingJumpLoss = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Landing", meta = (Units = "s"))
	float LandingRecoveryTime = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall Damage", meta = (Units = "cm/s"))
	float FallDamageMinSpeed = 1150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fall Damage", meta = (Units = "cm/s"))
	float FallDamageLethalSpeed = 2200.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (Units = "cm"))
	float StandingHalfHeight = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (Units = "cm"))
	float CrouchedHalfHeight = 60.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (Units = "cm"))
	float CapsuleRadius = 32.f;

	/** Eye height above the feet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (Units = "cm"))
	float StandingEyeHeight = 164.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape", meta = (Units = "cm"))
	float CrouchedEyeHeight = 112.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Shape")
	float CrouchBlendSpeed = 11.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (Units = "cm"))
	float MaxStepHeight = 42.f;
};
