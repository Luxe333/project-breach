#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TacCharacterMovement.generated.h"

class ATacCharacter;
class UTacMovementConfig;

DECLARE_MULTICAST_DELEGATE_OneParam(FTacLandedSignature, float /*FallSpeed*/);

/**
 * Predicted tactical movement.
 *
 * Adds two predicted inputs (quiet walk, sprint) and one predicted state (landing penalty) to the engine's character
 * movement. All three travel through the saved-move system, so replays after a server correction reproduce them.
 *
 * In the air, input works like classic arena shooters: it only adds a little speed along its own direction, which makes
 * air strafing and bunny hopping possible. Both depend only on the acceleration and rotation already sent with every
 * move, and on the jump flag, so the server reproduces them exactly.
 */
UCLASS()
class FPSGAME_API UTacCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	UTacCharacterMovement();

	//~ Player intent, set on the owning client only.
	void SetWantsToWalk(bool bWalk) { bWantsToWalk = bWalk; }
	void SetWantsToSprint(bool bSprint) { bWantsToSprint = bSprint; }

	/** Sprinting right now: input held, on the ground, upright and moving forwards. */
	bool IsSprinting() const;

	/** Moving in a way that makes no footstep noise. */
	bool IsQuiet() const;

	/** 0 = settled, 1 = just hit the ground hard. */
	float GetLandingPenalty() const { return LandingPenalty; }

	/** Full running speed with the current weapon. Accuracy penalties are measured against it. */
	float GetRunSpeed() const;

	/** Seconds a jump pressed in the air is kept for the landing. 0 = hopping is off. */
	float GetJumpBufferTime() const;

	/**
	 * One step of air strafing. Pure, so it can be unit tested.
	 *  WishDirection	normalised horizontal input direction
	 *  WishSpeed		speed the input may add along that direction
	 *  AddRate		speed added per second
	 *  MaxSpeed		horizontal speed the result never exceeds, unless it already did
	 */
	static FVector AirStrafe(const FVector& Velocity, const FVector& WishDirection, float WishSpeed, float AddRate, float MaxSpeed, float DeltaTime);

	/** Raised once per real landing, never while replaying moves. */
	FTacLandedSignature OnLandedWithSpeed;

	void ApplyConfig(const UTacMovementConfig& Config);

	//~ UCharacterMovementComponent
	virtual void InitializeComponent() override;
	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations) override;
	virtual bool CanAttemptJump() const override;
	using Super::DoJump;
	virtual bool DoJump(bool bReplayingMoves, float DeltaTime) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;

protected:
	virtual void PerformMovement(float DeltaTime) override;

private:
	friend class FTacSavedMove;

	const ATacCharacter* GetTacCharacter() const;

	uint8 bWantsToWalk : 1;
	uint8 bWantsToSprint : 1;

	float LandingPenalty = 0.f;

	/** Set by a landing that hops straight on: the rest of that move keeps its speed. Lives within one move only. */
	bool bHopLanding = false;

	UPROPERTY(Transient)
	TObjectPtr<const UTacMovementConfig> ActiveConfig;
};
