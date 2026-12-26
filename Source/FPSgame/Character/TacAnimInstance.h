#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CoreMinimal.h"
#include "TacAnimInstance.generated.h"

class UAnimSequence;
class UTacAnimationSet;
class UTacWeaponDefinition;

/** Layered one-shot animations. */
UENUM()
enum class ETacBodyAction : uint8
{
	Fire,		// mesh-space additive
	HitReact,	// local-space additive
	Reload,		// upper body
	Equip,		// upper body
	Throw,		// upper body
	Strike,		// upper body
	Count
};

/** How the left hand reaches the weapon held by the right one. */
struct FTacSupportGrip
{
	bool bEnabled = false;
	FName Bone;									// Carries the weapon.
	FTransform WeaponToBone = FTransform::Identity;
	FVector Point = FVector::ZeroVector;		// Weapon space.
};

/** Everything the worker thread needs to build one pose. Copied once per frame, so evaluation never touches the game thread. */
struct FTacPoseInputs
{
	struct FClip
	{
		const UAnimSequence* Sequence = nullptr;
		float Time = 0.f;
		float Weight = 0.f;
	};

	/** Full-body clips, blended by weight. Idle first. */
	TArray<FClip, TInlineAllocator<8>> Base;

	/** Upper-body clip on top of the base pose. */
	FClip UpperBody;

	FClip Fire;
	FClip HitReact;
	FClip Aim;			// Up or down pose, weight = how far.
	float CrouchAlpha = 0.f;

	FTacSupportGrip Support;

	/** Blade strike, swung procedurally from the right shoulder. Time < 0 when idle. */
	struct FStrike
	{
		float Time = -1.f;
		float WindUp = 0.1f;
		float Side = 1.f;
		bool bThrust = false;
	} Strike;

	/** Replaces everything else once the character is dead. */
	FClip Death;

	bool bFirstPerson = false;
};

struct FTacAnimInstanceProxy : public FAnimInstanceProxy
{
	FTacAnimInstanceProxy() = default;
	explicit FTacAnimInstanceProxy(UAnimInstance* Instance)
		: FAnimInstanceProxy(Instance)
	{
	}

	virtual void Initialize(UAnimInstance* InAnimInstance) override;
	virtual void PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds) override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	void EvaluateClip(const FTacPoseInputs::FClip& Clip, FPoseContext& Output) const;
	void BlendOver(FPoseContext& Base, const FPoseContext& Layer, float Weight) const;
	void ApplyCrouch(FPoseContext& Output, float Alpha) const;
	void ApplySupportHand(FPoseContext& Output, float Alpha) const;
	void ApplyStrike(FPoseContext& Output) const;
	void ApplyMontages(FPoseContext& Output);
	void CacheBoneWeights(const FBoneContainer& Bones);

	FTacPoseInputs Inputs;

	/** 1 for bones driven by upper-body actions. Rebuilt when the required bones change. */
	TArray<float> UpperBodyWeights;
	uint16 CachedBoneSerial = 0;
	bool bWeightsCached = false;
};

/**
 * Native animation graph for characters and first-person arms.
 *
 * Blends eight-way walk and jog sets by speed and direction, applies a mesh-space aim offset, layers actions on the
 * upper body and crouches procedurally with leg IK (the placeholder mannequin set has no crouch clips). It is
 * evaluated on the server as well: hitboxes follow exactly what players see.
 *
 * All clips come from UTacAnimationSet, one asset per weapon family, so animators never have to open this class.
 * Montages work as usual in the DefaultSlot, e.g. through ACharacter::PlayAnimMontage: gestures, scripted scenes.
 */
UCLASS(Transient, NotBlueprintable)
class FPSGAME_API UTacAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** First-person arms only play idle and actions; aim and movement come from the viewmodel component. */
	void SetFirstPerson(bool bInFirstPerson) { bFirstPerson = bInFirstPerson; }
	void SetAnimationSet(const UTacAnimationSet* InSet) { AnimationSet = InSet; }
	const UTacAnimationSet* GetAnimationSet() const { return AnimationSet; }

	/** Tells the left hand where to hold the weapon. Call after the skeletal mesh has been chosen. */
	void SetSupportGrip(const UTacWeaponDefinition& Weapon);

	/**
	 * Plays an action. Duration > 0 stretches the clip to exactly that time, so animation and gameplay stay in step.
	 * Weight < 1 only leans towards the clip, for clips borrowed from another kind of motion.
	 */
	void PlayAction(ETacBodyAction Action, UAnimSequence* Clip, float Duration = 0.f, float Weight = 1.f);
	void StopAction(ETacBodyAction Action);

	/** Swings the right arm for a blade strike that lands after WindUp. Slashes alternate sides. */
	void PlayStrike(bool bThrust, float WindUp);

	/** Plays a death clip and freezes on its last frame. */
	void PlayDeath(UAnimSequence* Clip);
	bool IsDead() const { return DeathClip != nullptr; }

	/** Socket transform in component space for the first frame of the idle pose. Used to place the arms in view. */
	static FTransform GetNeutralSocketTransform(const USkeletalMesh& Mesh, const UAnimSequence& Idle, FName Socket);

	/**
	 * Rotation relative to the grip socket that makes a weapon authored +X forward point straight ahead in the idle
	 * pose. Derived from the clip instead of typed in, so a new animation set needs no hand-tuned offsets.
	 */
	static FQuat GetGripAlignment(const USkeletalMesh& Mesh, const UAnimSequence& Idle, FName Socket);

	const FTacPoseInputs& GetInputs() const { return Inputs; }

protected:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	struct FActionState
	{
		TObjectPtr<UAnimSequence> Clip;
		float Time = 0.f;
		float Rate = 1.f;
		float Weight = 0.f;
		float MaxWeight = 1.f;
		bool bActive = false;
	};

	void UpdateLocomotion(float DeltaSeconds);
	void UpdateActions(float DeltaSeconds);

	UPROPERTY(Transient)
	TObjectPtr<const UTacAnimationSet> AnimationSet;

	/** Keeps the clips referenced while they play. */
	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> ActionClips[static_cast<int32>(ETacBodyAction::Count)];

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> DeathClip;

	FActionState Actions[static_cast<int32>(ETacBodyAction::Count)];
	FTacPoseInputs Inputs;

	bool bFirstPerson = false;
	float IdleTime = 0.f;
	float StridePhase = 0.f;
	float SmoothedSpeed = 0.f;
	float SmoothedDirection = 0.f;
	float FallAlpha = 0.f;
	float CrouchAlpha = 0.f;
	float DeathTime = 0.f;
	FTacPoseInputs::FStrike StrikeState;
};
