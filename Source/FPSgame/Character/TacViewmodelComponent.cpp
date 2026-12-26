#include "Character/TacViewmodelComponent.h"

#include "Camera/CameraComponent.h"
#include "Character/TacAnimInstance.h"
#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/TacAnimationSet.h"
#include "Data/TacItemDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Equipment/TacThrowable.h"
#include "Movement/TacCharacterMovement.h"
#include "Weapons/TacFirearm.h"

namespace
{
	constexpr float SpringStep = 1.f / 240.f;
	constexpr float InspectDuration = 2.6f;

	/** Grip position in camera space when a weapon does not override it: forward, right, up. */
	const FVector DefaultGripOffset(40.0, 11.5, -17.0);
}

void FTacSpring::Step(float DeltaSeconds, float Stiffness, float Damping)
{
	// Clamped so that a long hitch does not cost hundreds of iterations.
	float Remaining = FMath::Min(DeltaSeconds, 0.1f);
	while (Remaining > 0.f)
	{
		const float Delta = FMath::Min(Remaining, SpringStep);
		Velocity += (-Value * Stiffness - Velocity * Damping) * Delta;
		Value += Velocity * Delta;
		Remaining -= Delta;
	}
}

UTacViewmodelComponent::UTacViewmodelComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ATacCharacter* UTacViewmodelComponent::GetCharacter() const
{
	return Cast<ATacCharacter>(GetOwner());
}

void UTacViewmodelComponent::UpdateView(float DeltaSeconds)
{
	UpdateCamera(DeltaSeconds);
	UpdateArms(DeltaSeconds);
}

// ---------------------------------------------------------------------------------------------------------------------
// Camera
// ---------------------------------------------------------------------------------------------------------------------

void UTacViewmodelComponent::UpdateCamera(float DeltaSeconds)
{
	const ATacFirearm* Firearm = Cast<ATacFirearm>(GetCharacter()->GetInventory()->GetActiveWeapon());
	const UTacFirearmDefinition* Definition = Firearm ? Firearm->GetFirearm() : nullptr;

	// Show a share of the true aim offset. It is read from the same spray state that steers the bullets, so the view
	// can lag behind the pattern but never disagree with it.
	FVector2D Wanted = FVector2D::ZeroVector;
	float FollowSpeed = 14.f;
	float Recovery = 16.f;
	if (Definition)
	{
		const FTacSprayState Spray = Firearm->GetCurrentSpray();
		Wanted = FVector2D(Spray.Offset.X, Spray.Offset.Y) * Definition->Recoil.Camera.FollowFraction;
		FollowSpeed = Definition->Recoil.Camera.FollowSpeed;
		Recovery = Definition->Recoil.Camera.KickRecovery;
	}
	FollowedRecoil = FMath::Vector2DInterpTo(FollowedRecoil, Wanted, DeltaSeconds, FollowSpeed);
	CameraKick.Step(DeltaSeconds, Recovery * Recovery, Recovery * 1.7f);

	// Landing: a short dip that springs back.
	const float DipAcceleration = -LandingDip * 190.f - LandingDipVelocity * 22.f;
	LandingDipVelocity += DipAcceleration * FMath::Min(DeltaSeconds, 0.033f);
	LandingDip += LandingDipVelocity * FMath::Min(DeltaSeconds, 0.033f);

	CameraOffset = FRotator(FollowedRecoil.Y + CameraKick.Value.X, FollowedRecoil.X + CameraKick.Value.Y, CameraKick.Value.Z);
}

// ---------------------------------------------------------------------------------------------------------------------
// Arms
// ---------------------------------------------------------------------------------------------------------------------

void UTacViewmodelComponent::OnWeaponChanged()
{
	InspectTime = -1.f;
	RecoilOffset.Reset();
	RecoilRotation.Reset();

	const ATacCharacter* Character = GetCharacter();
	const ATacWeapon* Weapon = Character->GetInventory()->GetActiveWeapon();
	const UTacWeaponDefinition* Definition = Weapon ? Weapon->GetDefinition() : nullptr;
	const USkeletalMesh* ArmsMesh = Character->GetArmsMesh()->GetSkeletalMeshAsset();
	if (!Definition || !ArmsMesh || !Definition->Animations || !Definition->Animations->Idle)
	{
		return;
	}
	// Undo wherever the idle animation holds the weapon, and its grip ends up exactly at the camera origin, pointing
	// forwards. Must use the same alignment as ATacWeapon::RefreshAttachment.
	const UAnimSequence& Idle = *Definition->Animations->Idle;
	const FTransform Alignment(UTacAnimInstance::GetGripAlignment(*ArmsMesh, Idle, ATacWeapon::GripSocket));
	NeutralArms = (Alignment * UTacAnimInstance::GetNeutralSocketTransform(*ArmsMesh, Idle, ATacWeapon::GripSocket)).Inverse();
}

void UTacViewmodelComponent::OnWeaponFired()
{
	InspectTime = -1.f;
	const ATacFirearm* Firearm = Cast<ATacFirearm>(GetCharacter()->GetInventory()->GetActiveWeapon());
	const UTacFirearmDefinition* Definition = Firearm ? Firearm->GetFirearm() : nullptr;
	if (!Definition)
	{
		return;
	}

	const FTacViewmodelRecoil& Recoil = Definition->Recoil.Viewmodel;
	const float Scale = Firearm->IsScoped() ? 0.35f : 1.f;
	RecoilOffset.Velocity += FVector(-Recoil.KickBack, 0.0, Recoil.KickUp) * 22.f * Scale;
	RecoilRotation.Velocity += FVector(Recoil.PitchUp, FMath::FRandRange(-Recoil.YawJitter, Recoil.YawJitter), FMath::FRandRange(-Recoil.RollJitter, Recoil.RollJitter)) * 22.f * Scale;

	const FTacCameraRecoil& Camera = Definition->Recoil.Camera;
	CameraKick.Velocity += FVector(Camera.KickPitch, 0.0, FMath::RandBool() ? Camera.KickRoll : -Camera.KickRoll) * Camera.KickRecovery;
}

void UTacViewmodelComponent::OnStrike(bool bThrust, float WindUp)
{
	InspectTime = -1.f;
	StrikeTime = 0.f;
	StrikeWindUp = FMath::Max(0.05f, WindUp);
	bStrikeThrust = bThrust;
	// Slashes alternate: right to left, then back.
	SlashSide = bThrust ? SlashSide : -SlashSide;
	CameraKick.Velocity += bThrust ? FVector(-10.0, 0.0, 0.0) : FVector(-3.0, 2.0 * SlashSide, 6.0 * SlashSide);
}

void UTacViewmodelComponent::OnLanded(float FallSpeed)
{
	const float Severity = FMath::Clamp((FallSpeed - 150.f) / 900.f, 0.f, 1.f);
	LandingDipVelocity -= 150.f * Severity;
	RecoilOffset.Velocity += FVector(0.0, 0.0, -70.0) * Severity;
	RecoilRotation.Velocity += FVector(-55.0, 0.0, 0.0) * Severity;
}

void UTacViewmodelComponent::OnDamaged(const FVector& LocalDirection, float Amount)
{
	// A jolt away from the shooter. Visual only: the aim itself is never disturbed by being hit.
	const float Strength = FMath::Clamp(Amount / 40.f, 0.2f, 1.f);
	CameraKick.Velocity += FVector(LocalDirection.X * 26.0, -LocalDirection.Y * 12.0, LocalDirection.Y * 30.0) * Strength;
	InspectTime = -1.f;
}

void UTacViewmodelComponent::PlayInspect()
{
	if (InspectTime < 0.f)
	{
		InspectTime = 0.f;
	}
}

void UTacViewmodelComponent::UpdateArms(float DeltaSeconds)
{
	ATacCharacter* Character = GetCharacter();
	const ATacWeapon* Weapon = Character->GetInventory()->GetActiveWeapon();
	const ATacFirearm* Firearm = Cast<ATacFirearm>(Weapon);
	const UTacWeaponDefinition* Definition = Weapon ? Weapon->GetDefinition() : nullptr;
	const UTacFirearmDefinition* FirearmDefinition = Firearm ? Firearm->GetFirearm() : nullptr;
	const UTacCharacterMovement* Movement = Character->GetTacMovement();

	const float Stiffness = FirearmDefinition ? FirearmDefinition->Recoil.Viewmodel.Stiffness : 260.f;
	const float Damping = FirearmDefinition ? FirearmDefinition->Recoil.Viewmodel.Damping : 22.f;
	RecoilOffset.Step(DeltaSeconds, Stiffness, Damping);
	RecoilRotation.Step(DeltaSeconds, Stiffness, Damping);

	// Sway: the weapon trails quick turns of the view.
	const FRotator Aim = Character->GetBaseAimRotation();
	if (bHasPreviousAim && DeltaSeconds > 0.f)
	{
		const FRotator Turn = (Aim - PreviousAim).GetNormalized();
		Sway.Velocity += FVector(FMath::Clamp(Turn.Pitch, -6.0, 6.0), FMath::Clamp(Turn.Yaw, -6.0, 6.0), 0.0) * -9.0;
	}
	PreviousAim = Aim;
	bHasPreviousAim = true;
	Sway.Step(DeltaSeconds, 120.f, 18.f);
	Sway.Value = Sway.Value.BoundToCube(5.0);

	// Bob follows the distance walked, so steps and motion stay in phase at every speed.
	const float Speed = static_cast<float>(Character->GetVelocity().Size2D());
	const bool bGrounded = Movement->IsMovingOnGround();
	const float SpeedAlpha = FMath::Clamp(Speed / FMath::Max(Movement->GetRunSpeed(), 1.f), 0.f, 1.3f);
	BobPhase = FMath::Fmod(BobPhase + Speed * DeltaSeconds / 165.f, 2.f);
	BobAmount = FMath::FInterpTo(BobAmount, bGrounded ? SpeedAlpha : 0.f, DeltaSeconds, 9.f);

	SprintAlpha = FMath::FInterpTo(SprintAlpha, Character->IsSprinting() ? 1.f : 0.f, DeltaSeconds, 11.f);
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, Character->IsCrouched() ? 1.f : 0.f, DeltaSeconds, 10.f);
	ScopeAlpha = FMath::FInterpTo(ScopeAlpha, Firearm && Firearm->GetZoomFactor() > 1.f ? 1.f : 0.f, DeltaSeconds, 16.f);
	const ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
	PrimedAlpha = FMath::FInterpTo(PrimedAlpha, Throwable && Throwable->IsPrimed() ? 1.f : 0.f, DeltaSeconds, 14.f);

	// Hidden behind a full-screen optic.
	const bool bHideArms = !Character->IsAlive() || (Firearm && Firearm->HasFullScopeOverlay());
	Character->GetArmsMesh()->SetHiddenInGame(bHideArms, true);
	if (!Definition || bHideArms)
	{
		return;
	}

	FVector Position = Definition->Presentation.ViewmodelOffset.IsNearlyZero() ? DefaultGripOffset : Definition->Presentation.ViewmodelOffset;
	FRotator Rotation = FRotator::ZeroRotator;

	// Draw: the weapon comes up from below.
	const float Raise = FMath::InterpEaseOut(0.f, 1.f, Weapon->GetEquipAlpha(), 2.4f);
	Position += FVector(-4.0, 2.0, -24.0) * (1.f - Raise);
	Rotation.Pitch -= 34.f * (1.f - Raise);

	// Reload: tilt the receiver into view, hold, return. The hands themselves are animated by the clip.
	if (Firearm && Firearm->IsReloading())
	{
		const float Alpha = Firearm->GetReloadAlpha();
		const float Tilt = FMath::SmoothStep(0.f, 0.16f, Alpha) * (1.f - FMath::SmoothStep(0.82f, 1.f, Alpha));
		Position += FVector(-3.0, -2.5, 2.0) * Tilt;
		Rotation += FRotator(7.0, -7.0, -16.0) * Tilt;
	}

	// Inspection: roll the weapon to show one side, then the other, like checking a hull for damage.
	if (InspectTime >= 0.f)
	{
		InspectTime += DeltaSeconds;
		const float Alpha = InspectTime / InspectDuration;
		if (Alpha >= 1.f || SprintAlpha > 0.3f)
		{
			InspectTime = -1.f;
		}
		else
		{
			const float Envelope = FMath::SmoothStep(0.f, 0.14f, Alpha) * (1.f - FMath::SmoothStep(0.86f, 1.f, Alpha));
			const float Turn = FMath::Lerp(1.f, -1.f, FMath::SmoothStep(0.4f, 0.6f, Alpha));
			Position += FVector(-4.0, -7.0, 5.0) * Envelope;
			Rotation += FRotator(11.0 * Envelope, -24.0 * Turn * Envelope, 46.0 * Turn * Envelope);
		}
	}

	// Blade strike, scripted in camera space so the blade always stays in view. The cut happens when the strike lands.
	if (StrikeTime >= 0.f)
	{
		StrikeTime += DeltaSeconds;
		const float W = StrikeWindUp;
		if (StrikeTime >= W + 0.36f)
		{
			StrikeTime = -1.f;
		}
		else
		{
			const float Cut = FMath::SmoothStep(W - 0.04f, W + 0.05f, StrikeTime);
			const float Ready = FMath::SmoothStep(0.f, W, StrikeTime) * (1.f - Cut);
			const float Follow = Cut * (1.f - FMath::SmoothStep(W + 0.09f, W + 0.36f, StrikeTime));
			if (bStrikeThrust)
			{
				// Draw back with the point raised, then drive it forward and down.
				Position += FVector(-7.0, 2.0, 1.5) * Ready + FVector(15.0, -4.0, -2.5) * Follow;
				Rotation += FRotator(12.0 * Ready - 30.0 * Follow, -4.0 * Ready + 6.0 * Follow, -8.0 * Follow);
			}
			else
			{
				// Raise to one side, sweep across and down to the other.
				const double S = SlashSide;
				Position += FVector(-2.0, 6.0 * S, 4.0) * Ready + FVector(6.0, -11.0 * S, -4.0) * Follow;
				Rotation += FRotator(6.0 * Ready - 14.0 * Follow, 16.0 * S * Ready - 30.0 * S * Follow, 24.0 * S * Ready - 34.0 * S * Follow);
			}
		}
	}

	// Sprint: muzzle down and across the body. The pose itself tells everyone the weapon is not ready.
	Position += FVector(-5.0, -5.0, -3.5) * SprintAlpha;
	Rotation += FRotator(-24.0, -38.0, 8.0) * SprintAlpha;

	Position += FVector(0.0, -1.5, 0.8) * CrouchAlpha;
	Rotation.Roll -= 5.f * CrouchAlpha;

	// Plain zoom optics: bring the weapon to the centre of the screen.
	Position = FMath::Lerp(Position, FVector(Position.X - 6.0, 0.0, Definition->Presentation.MuzzleOffset.Z * -1.0 - 3.5), static_cast<double>(ScopeAlpha));

	Position += FVector(-9.0, 4.0, 7.0) * PrimedAlpha;
	Rotation.Pitch += 24.f * PrimedAlpha;

	const float Stillness = 1.f - 0.85f * ScopeAlpha;
	const float BobScale = BobAmount * Stillness * FMath::Lerp(1.f, 1.7f, SprintAlpha);
	const float PhaseRadians = BobPhase * UE_PI;
	Position += FVector(0.0, FMath::Sin(PhaseRadians) * 0.75, -FMath::Abs(FMath::Cos(PhaseRadians)) * 0.85) * BobScale;
	Rotation.Roll += FMath::Sin(PhaseRadians) * 0.9f * BobScale;

	// Slow breathing while standing still.
	const float Breath = FMath::Sin(GetWorld()->GetTimeSeconds() * 1.25f) * (1.f - FMath::Min(BobAmount, 1.f)) * Stillness;
	Position.Z += Breath * 0.18f;
	Rotation.Pitch += Breath * 0.22f;

	Position += RecoilOffset.Value + FVector(0.0, Sway.Value.Y * 0.28, Sway.Value.X * 0.28) * Stillness;
	Rotation += FRotator(RecoilRotation.Value.X + Sway.Value.X * 0.9 * Stillness, RecoilRotation.Value.Y + Sway.Value.Y * 0.9 * Stillness,
		RecoilRotation.Value.Z + Sway.Value.Y * 0.7 * Stillness);

	Character->GetArmsMesh()->SetRelativeTransform(NeutralArms * FTransform(Rotation, Position));
}
