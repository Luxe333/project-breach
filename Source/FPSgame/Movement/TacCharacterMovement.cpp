#include "Movement/TacCharacterMovement.h"

#include "Character/TacCharacter.h"
#include "Core/TacContent.h"
#include "Data/TacMovementConfig.h"

/** Saved move carrying the extra inputs and the predicted landing state. */
class FTacSavedMove : public FSavedMove_Character
{
	using Super = FSavedMove_Character;

public:
	uint8 bWantsToWalk : 1;
	uint8 bWantsToSprint : 1;
	float StartLandingPenalty;

	FTacSavedMove()
		: bWantsToWalk(false)
		, bWantsToSprint(false)
		, StartLandingPenalty(0.f)
	{
	}

	virtual void Clear() override
	{
		Super::Clear();
		bWantsToWalk = false;
		bWantsToSprint = false;
		StartLandingPenalty = 0.f;
	}

	virtual uint8 GetCompressedFlags() const override
	{
		uint8 Flags = Super::GetCompressedFlags();
		if (bWantsToWalk)
		{
			Flags |= FLAG_Custom_0;
		}
		if (bWantsToSprint)
		{
			Flags |= FLAG_Custom_1;
		}
		return Flags;
	}

	virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
	{
		const FTacSavedMove* Other = static_cast<const FTacSavedMove*>(NewMove.Get());
		if (bWantsToWalk != Other->bWantsToWalk || bWantsToSprint != Other->bWantsToSprint)
		{
			return false;
		}
		// Speed changes continuously while recovering from a landing, so those moves must stay separate.
		if (StartLandingPenalty > 0.f || Other->StartLandingPenalty > 0.f)
		{
			return false;
		}
		return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
	}

	virtual void SetMoveFor(ACharacter* Character, float InDeltaTime, const FVector& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
	{
		Super::SetMoveFor(Character, InDeltaTime, NewAccel, ClientData);
		if (const UTacCharacterMovement* Movement = Cast<UTacCharacterMovement>(Character->GetCharacterMovement()))
		{
			bWantsToWalk = Movement->bWantsToWalk;
			bWantsToSprint = Movement->bWantsToSprint;
			StartLandingPenalty = Movement->LandingPenalty;
		}
	}

	virtual void PrepMoveFor(ACharacter* Character) override
	{
		Super::PrepMoveFor(Character);
		if (UTacCharacterMovement* Movement = Cast<UTacCharacterMovement>(Character->GetCharacterMovement()))
		{
			Movement->LandingPenalty = StartLandingPenalty;
		}
	}
};

class FTacPredictionData : public FNetworkPredictionData_Client_Character
{
	using Super = FNetworkPredictionData_Client_Character;

public:
	explicit FTacPredictionData(const UCharacterMovementComponent& Movement)
		: Super(Movement)
	{
	}

	virtual FSavedMovePtr AllocateNewMove() override
	{
		return FSavedMovePtr(new FTacSavedMove());
	}
};

UTacCharacterMovement::UTacCharacterMovement()
{
	bWantsInitializeComponent = true;
	bWantsToWalk = false;
	bWantsToSprint = false;

	NavAgentProps.bCanCrouch = true;
	NavAgentProps.bCanJump = true;
	bCanWalkOffLedgesWhenCrouching = true;
	bUseSeparateBrakingFriction = false;
	BrakingFrictionFactor = 1.f;
	BrakingSubStepTime = 1.f / 60.f;

	// Air movement is handled by CalcVelocity: no friction, no braking, no engine boosts.
	FallingLateralFriction = 0.f;
	BrakingDecelerationFalling = 0.f;
	AirControlBoostMultiplier = 0.f;
	AirControlBoostVelocityThreshold = 0.f;

	// Small corrections are blended out quickly; remote players are drawn close to their authoritative position,
	// which keeps the rewind done by lag compensation short and honest.
	NetworkSmoothingMode = ENetworkSmoothingMode::Exponential;
	NetworkSimulatedSmoothLocationTime = 0.05f;
	NetworkSimulatedSmoothRotationTime = 0.03f;
	ListenServerNetworkSimulatedSmoothLocationTime = 0.04f;
	ListenServerNetworkSimulatedSmoothRotationTime = 0.03f;
	bNetworkAlwaysReplicateTransformUpdateTimestamp = true;
}

void UTacCharacterMovement::InitializeComponent()
{
	Super::InitializeComponent();
	ApplyConfig(UTacContent::Get().GetMovement());
}

void UTacCharacterMovement::ApplyConfig(const UTacMovementConfig& Config)
{
	ActiveConfig = &Config;
	MaxWalkSpeed = Config.RunSpeed;
	MaxWalkSpeedCrouched = Config.RunSpeed * Config.CrouchSpeedScale;
	MaxAcceleration = Config.Acceleration;
	GroundFriction = Config.GroundFriction;
	BrakingDecelerationWalking = Config.BrakingDeceleration;
	JumpZVelocity = Config.JumpVelocity;
	GravityScale = Config.GravityScale;
	AirControl = Config.AirControl;
	MaxStepHeight = Config.MaxStepHeight;
	SetCrouchedHalfHeight(Config.CrouchedHalfHeight);
}

const ATacCharacter* UTacCharacterMovement::GetTacCharacter() const
{
	return Cast<ATacCharacter>(CharacterOwner);
}

float UTacCharacterMovement::GetRunSpeed() const
{
	const ATacCharacter* Character = GetTacCharacter();
	return MaxWalkSpeed * (Character ? Character->GetWeaponSpeedScale() : 1.f);
}

bool UTacCharacterMovement::IsSprinting() const
{
	if (!bWantsToSprint || bWantsToWalk || !IsMovingOnGround() || IsCrouching() || LandingPenalty > 0.1f || !UpdatedComponent)
	{
		return false;
	}
	// Forward cone only, so sprint can never be used to strafe in a duel. Acceleration and yaw are both part of the
	// move sent to the server, which makes the test identical on both sides.
	const FVector Direction = Acceleration.GetSafeNormal2D();
	return !Direction.IsNearlyZero() && (Direction | UpdatedComponent->GetForwardVector().GetSafeNormal2D()) > 0.6f;
}

bool UTacCharacterMovement::IsQuiet() const
{
	return IsCrouching() || Velocity.SizeSquared2D() < FMath::Square(GetRunSpeed() * 0.6f);
}

float UTacCharacterMovement::GetMaxSpeed() const
{
	if (MovementMode != MOVE_Walking && MovementMode != MOVE_NavWalking && MovementMode != MOVE_Falling)
	{
		return Super::GetMaxSpeed();
	}

	const ATacCharacter* Character = GetTacCharacter();
	if (!Character || !ActiveConfig)
	{
		return Super::GetMaxSpeed();
	}
	if (Character->IsMovementLocked())
	{
		return 0.f;
	}

	float Speed = GetRunSpeed();
	if (IsCrouching())
	{
		Speed *= ActiveConfig->CrouchSpeedScale;
	}
	else if (bWantsToWalk)
	{
		Speed *= ActiveConfig->WalkSpeedScale;
	}
	else if (IsSprinting())
	{
		Speed *= ActiveConfig->SprintSpeedScale;
	}
	return Speed * (1.f - ActiveConfig->LandingSlow * LandingPenalty);
}

void UTacCharacterMovement::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bWantsToWalk = (Flags & FSavedMove_Character::FLAG_Custom_0) != 0;
	bWantsToSprint = (Flags & FSavedMove_Character::FLAG_Custom_1) != 0;
}

FNetworkPredictionData_Client* UTacCharacterMovement::GetPredictionData_Client() const
{
	if (!ClientPredictionData)
	{
		UTacCharacterMovement* MutableThis = const_cast<UTacCharacterMovement*>(this);
		MutableThis->ClientPredictionData = new FTacPredictionData(*this);
	}
	return ClientPredictionData;
}

void UTacCharacterMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);

	if (LandingPenalty > 0.f && IsMovingOnGround() && ActiveConfig)
	{
		LandingPenalty = FMath::Max(0.f, LandingPenalty - DeltaSeconds / FMath::Max(ActiveConfig->LandingRecoveryTime, 0.01f));
	}
}

float UTacCharacterMovement::GetJumpBufferTime() const
{
	return ActiveConfig ? ActiveConfig->JumpBufferTime : 0.f;
}

FVector UTacCharacterMovement::AirStrafe(const FVector& Velocity, const FVector& WishDirection, float WishSpeed, float AddRate, float MaxSpeed, float DeltaTime)
{
	FVector Result = Velocity;
	// Only the part of the velocity along the input counts. Turning moves the input away from the velocity, which is
	// what lets speed grow while strafing through a curve, and only then.
	const float Missing = WishSpeed - static_cast<float>(FVector::DotProduct(FVector(Velocity.X, Velocity.Y, 0.0), WishDirection));
	if (Missing > 0.f)
	{
		Result += WishDirection * FMath::Min(AddRate * DeltaTime, Missing);
	}
	const double Before = Velocity.Size2D();
	const double After = Result.Size2D();
	const double Limit = FMath::Max(static_cast<double>(MaxSpeed), Before);
	if (After > Limit && After > UE_KINDA_SMALL_NUMBER)
	{
		Result.X *= Limit / After;
		Result.Y *= Limit / After;
	}
	return Result;
}

void UTacCharacterMovement::PerformMovement(float DeltaTime)
{
	// The hop has been carried out (or refused) by the jump check that runs before every move.
	bHopLanding = false;
	Super::PerformMovement(DeltaTime);
}

void UTacCharacterMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (bHopLanding && IsMovingOnGround())
	{
		return;		// Touching down between two hops: the jump on the next move takes this speed along.
	}
	if (!IsFalling() || !ActiveConfig || !ActiveConfig->bAirStrafing || HasAnimRootMotion() || DeltaTime < UE_SMALL_NUMBER)
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}
	// While falling, Acceleration holds the input scaled by air control. Only its direction is used.
	const FVector Wish = Acceleration.GetSafeNormal2D();
	if (Wish.IsNearlyZero())
	{
		return;
	}
	const float Ground = GetMaxSpeed();
	Velocity = AirStrafe(Velocity, Wish, FMath::Min(ActiveConfig->AirStrafeSpeed, Ground), ActiveConfig->AirAcceleration * Ground,
		GetRunSpeed() * ActiveConfig->MaxAirSpeedScale, DeltaTime);
}

void UTacCharacterMovement::ProcessLanded(const FHitResult& Hit, float RemainingTime, int32 Iterations)
{
	const float FallSpeed = -static_cast<float>(Velocity.Z);
	// The jump flag survives the landing only when the jump was pressed just before it (see ATacCharacter::ClearJumpInput).
	bHopLanding = CharacterOwner && CharacterOwner->bPressedJump && GetJumpBufferTime() > 0.f && CanAttemptJump();
	if (ActiveConfig)
	{
		const float Severity = FMath::GetMappedRangeValueClamped(
			FVector2f(ActiveConfig->LandingPenaltyMinSpeed, ActiveConfig->LandingPenaltyMaxSpeed), FVector2f(0.f, 1.f), FallSpeed);
		LandingPenalty = FMath::Max(LandingPenalty, Severity * (bHopLanding ? ActiveConfig->HopLandingPenalty : 1.f));
	}

	Super::ProcessLanded(Hit, RemainingTime, Iterations);

	if (CharacterOwner && !CharacterOwner->bClientUpdating)
	{
		OnLandedWithSpeed.Broadcast(FallSpeed);
	}
}

bool UTacCharacterMovement::CanAttemptJump() const
{
	const ATacCharacter* Character = GetTacCharacter();
	return Super::CanAttemptJump() && !bWantsToCrouch && !(Character && Character->IsMovementLocked());
}

bool UTacCharacterMovement::DoJump(bool bReplayingMoves, float DeltaTime)
{
	const float FullJumpVelocity = JumpZVelocity;
	if (ActiveConfig)
	{
		JumpZVelocity *= 1.f - ActiveConfig->LandingJumpLoss * LandingPenalty;
	}
	const bool bJumped = Super::DoJump(bReplayingMoves, DeltaTime);
	JumpZVelocity = FullJumpVelocity;
	return bJumped;
}
