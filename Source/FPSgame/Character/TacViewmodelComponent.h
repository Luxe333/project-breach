#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TacViewmodelComponent.generated.h"

class ATacCharacter;
class UTacWeaponDefinition;
struct FTacViewmodelRecoil;

/** Damped spring used for all secondary motion of the arms. Integrated in fixed steps, so it behaves the same at any frame rate. */
struct FTacSpring
{
	FVector Value = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;

	void Step(float DeltaSeconds, float Stiffness, float Damping);
	void Reset() { Value = Velocity = FVector::ZeroVector; }
};

/**
 * Presentation of the first-person view: where the arms are, how they move, and what the camera adds on top of the
 * player's aim. Runs only for the character the local player looks through. It reads gameplay state and never writes
 * it: nothing in here can move a bullet.
 */
UCLASS(ClassGroup = (Tactical))
class FPSGAME_API UTacViewmodelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacViewmodelComponent();

	/** Called by the character after its camera has been positioned. */
	void UpdateView(float DeltaSeconds);

	/** Recoil, flinch and landing dip to add to the player's aim for rendering. */
	FRotator GetCameraOffset() const { return CameraOffset; }
	float GetCameraDrop() const { return LandingDip; }

	//~ Events
	void OnWeaponChanged();
	void OnWeaponFired();
	/** Blade strike: a sweep across the view for a slash, a drive forward for a thrust. The blade lands after WindUp. */
	void OnStrike(bool bThrust, float WindUp);
	void OnLanded(float FallSpeed);
	void OnDamaged(const FVector& LocalDirection, float Amount);
	void PlayInspect();
	void CancelInspect() { InspectTime = -1.f; }
	bool IsInspecting() const { return InspectTime >= 0.f; }

private:
	ATacCharacter* GetCharacter() const;
	void UpdateCamera(float DeltaSeconds);
	void UpdateArms(float DeltaSeconds);

	/** Offset of the arms component that puts the weapon's grip at the camera origin, pointing forwards. */
	FTransform NeutralArms = FTransform::Identity;

	//~ Camera
	FRotator CameraOffset = FRotator::ZeroRotator;
	FVector2D FollowedRecoil = FVector2D::ZeroVector;
	FTacSpring CameraKick;		// pitch, yaw, roll in degrees
	float LandingDip = 0.f;
	float LandingDipVelocity = 0.f;

	//~ Arms
	FTacSpring RecoilOffset;	// cm
	FTacSpring RecoilRotation;	// pitch, yaw, roll in degrees
	FTacSpring Sway;			// pitch, yaw lag of the weapon behind the view
	FRotator PreviousAim = FRotator::ZeroRotator;
	float BobPhase = 0.f;
	float BobAmount = 0.f;
	float SprintAlpha = 0.f;
	float CrouchAlpha = 0.f;
	float ScopeAlpha = 0.f;
	float PrimedAlpha = 0.f;
	float InspectTime = -1.f;
	float StrikeTime = -1.f;
	float StrikeWindUp = 0.1f;
	float SlashSide = 1.f;
	bool bStrikeThrust = false;
	bool bHasPreviousAim = false;
};
