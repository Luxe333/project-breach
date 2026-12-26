#include "Character/TacAnimInstance.h"

#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "Animation/Skeleton.h"
#include "AnimationRuntime.h"
#include "BoneIndices.h"
#include "Components/SkeletalMeshComponent.h"
#include "Data/TacAnimationSet.h"
#include "Data/TacItemDefinition.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TwoBoneIK.h"
#include "Weapons/TacWeapon.h"

namespace
{
	/** Pitch at which the additive aim poses were authored. */
	constexpr float AimPoseAngle = 90.f;

	/** How far the pelvis sinks in a full crouch. */
	constexpr double CrouchPelvisDrop = 43.0;

	/** Forward lean of the spine in a full crouch, undone again at the neck so the aim stays level. */
	constexpr double CrouchLeanDegrees = 17.0;

	constexpr float LocomotionDeadZone = 12.f;

	/** Distance from the bones of the hand to the skin of the palm. */
	constexpr double PalmThickness = 2.2;

	/** Turns the left hand further under the fore-end, which keeps the thumb out of the line of sight. */
	constexpr double SupportHandRollDegrees = 22.0;

	/** Where the left thumb points, in weapon space: forwards, against the side of the fore-end. */
	const FVector ThumbDirection(0.92, 0.22, 0.2);

	FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, FName Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index)) : FCompactPoseBoneIndex(INDEX_NONE);
	}

	float WrapTime(float Time, float Length)
	{
		return Length > 0.f ? FMath::Fmod(Time, Length) : 0.f;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Worker thread
// ---------------------------------------------------------------------------------------------------------------------

void FTacAnimInstanceProxy::Initialize(UAnimInstance* InAnimInstance)
{
	FAnimInstanceProxy::Initialize(InAnimInstance);
	RegisterSlotNodeWithAnimInstance(FAnimSlotGroup::DefaultSlotName);
	bWeightsCached = false;
}

void FTacAnimInstanceProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FAnimInstanceProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	Inputs = CastChecked<UTacAnimInstance>(InAnimInstance)->GetInputs();
}

void FTacAnimInstanceProxy::CacheBoneWeights(const FBoneContainer& Bones)
{
	const int32 NumBones = Bones.GetCompactPoseNumBones();
	UpperBodyWeights.SetNumZeroed(NumBones);

	const int32 SpineIndex = Bones.GetPoseBoneIndexForBoneName(TEXT("spine_03"));
	const FCompactPoseBoneIndex Spine = SpineIndex != INDEX_NONE ? Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(SpineIndex)) : FCompactPoseBoneIndex(INDEX_NONE);
	for (int32 Index = 0; Index < NumBones; ++Index)
	{
		const FCompactPoseBoneIndex Bone(Index);
		const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(Bone);
		const bool bParentDriven = Parent.GetInt() != INDEX_NONE && UpperBodyWeights[Parent.GetInt()] > 0.f;
		UpperBodyWeights[Index] = Bone == Spine || bParentDriven ? 1.f : 0.f;
	}
	bWeightsCached = true;
}

void FTacAnimInstanceProxy::EvaluateClip(const FTacPoseInputs::FClip& Clip, FPoseContext& Output) const
{
	Output.Curve.InitFrom(Output.Pose.GetBoneContainer());
	if (!Clip.Sequence)
	{
		Output.ResetToRefPose();
		return;
	}
	FAnimationPoseData PoseData(Output);
	const FAnimExtractContext Extraction(static_cast<double>(Clip.Time), false);
	Clip.Sequence->GetAnimationPose(PoseData, Extraction);

	if (!Clip.Sequence->IsValidAdditive())
	{
		// Several clips carry their travel on the root bone. Movement belongs to the movement component alone.
		const FCompactPoseBoneIndex Root(0);
		Output.Pose[Root] = Output.Pose.GetRefPose(Root);
	}
}

void FTacAnimInstanceProxy::BlendOver(FPoseContext& Base, const FPoseContext& Layer, float Weight) const
{
	FPoseContext Blended(Base);
	FAnimationPoseData BlendedData(Blended);
	const FAnimationPoseData BaseData(Base);
	const FAnimationPoseData LayerData(const_cast<FPoseContext&>(Layer));
	FAnimationRuntime::BlendTwoPosesTogether(BaseData, LayerData, 1.f - Weight, BlendedData);
	Base = Blended;
}

bool FTacAnimInstanceProxy::Evaluate(FPoseContext& Output)
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	if (!bWeightsCached || CachedBoneSerial != Bones.GetSerialNumber() || UpperBodyWeights.Num() != Bones.GetCompactPoseNumBones())
	{
		CacheBoneWeights(Bones);
		CachedBoneSerial = Bones.GetSerialNumber();
	}

	if (Inputs.Death.Sequence && Inputs.Death.Weight >= 1.f)
	{
		EvaluateClip(Inputs.Death, Output);
		return true;
	}

	// Full body.
	if (Inputs.Base.Num() == 0)
	{
		Output.ResetToRefPose();
		return true;
	}
	EvaluateClip(Inputs.Base[0], Output);
	float Accumulated = Inputs.Base[0].Weight;
	for (int32 Index = 1; Index < Inputs.Base.Num(); ++Index)
	{
		const FTacPoseInputs::FClip& Clip = Inputs.Base[Index];
		if (Clip.Weight <= KINDA_SMALL_NUMBER || !Clip.Sequence)
		{
			continue;
		}
		Accumulated += Clip.Weight;
		FPoseContext Layer(Output);
		EvaluateClip(Clip, Layer);
		// Incremental weighted average: after the last clip every one has contributed its own weight.
		BlendOver(Output, Layer, Clip.Weight / Accumulated);
	}

	// Upper-body action.
	if (Inputs.UpperBody.Sequence && Inputs.UpperBody.Weight > KINDA_SMALL_NUMBER)
	{
		FPoseContext Layer(Output);
		EvaluateClip(Inputs.UpperBody, Layer);

		TArray<float> Weights = UpperBodyWeights;
		for (float& Weight : Weights)
		{
			Weight = (Inputs.bFirstPerson ? 1.f : Weight) * Inputs.UpperBody.Weight;
		}
		FPoseContext Blended(Output);
		FAnimationPoseData BlendedData(Blended);
		const FAnimationPoseData BaseData(Output);
		const FAnimationPoseData LayerData(Layer);
		FAnimationRuntime::BlendTwoPosesTogetherPerBone(BaseData, LayerData, Weights, BlendedData);
		Output = Blended;
	}

	if (Inputs.CrouchAlpha > KINDA_SMALL_NUMBER)
	{
		ApplyCrouch(Output, Inputs.CrouchAlpha);
	}

	// Additives.
	const auto AddLayer = [this, &Output](const FTacPoseInputs::FClip& Clip)
	{
		if (!Clip.Sequence || Clip.Weight <= KINDA_SMALL_NUMBER || !Clip.Sequence->IsValidAdditive())
		{
			return;
		}
		FPoseContext Additive(Output, true);
		EvaluateClip(Clip, Additive);
		FAnimationPoseData BaseData(Output);
		const FAnimationPoseData AdditiveData(Additive);
		FAnimationRuntime::AccumulateAdditivePose(BaseData, AdditiveData, Clip.Weight, Clip.Sequence->GetAdditiveAnimType());
		Output.Pose.NormalizeRotations();
	};
	AddLayer(Inputs.Aim);
	AddLayer(Inputs.Fire);
	AddLayer(Inputs.HitReact);

	// Last, because everything above moves the weapon. Clips that need both hands elsewhere fade the correction out.
	if (Inputs.Support.bEnabled && Inputs.UpperBody.Weight < 1.f)
	{
		ApplySupportHand(Output, 1.f - Inputs.UpperBody.Weight);
	}

	if (Inputs.Strike.Time >= 0.f && !Inputs.bFirstPerson)
	{
		ApplyStrike(Output);
	}

	ApplyMontages(Output);

	if (Inputs.Death.Sequence)
	{
		FPoseContext Layer(Output);
		EvaluateClip(Inputs.Death, Layer);
		BlendOver(Output, Layer, Inputs.Death.Weight);
	}
	return true;
}

void FTacAnimInstanceProxy::ApplyMontages(FPoseContext& Output)
{
	// The same steps as a slot node in an animation blueprint.
	const FName Slot = FAnimSlotGroup::DefaultSlotName;
	float SlotWeight = 0.f;
	float SourceWeight = 1.f;
	float TotalWeight = 0.f;
	GetSlotWeight(Slot, SlotWeight, SourceWeight, TotalWeight);
	UpdateSlotNodeWeight(Slot, SlotWeight, 1.f);
	if (SlotWeight <= ZERO_ANIMWEIGHT_THRESH)
	{
		return;
	}
	FPoseContext Source(Output);
	Source = Output;
	const FAnimationPoseData SourceData(Source);
	FAnimationPoseData OutputData(Output);
	SlotEvaluatePose(Slot, SourceData, SourceWeight, OutputData, SlotWeight, TotalWeight);
}

void FTacAnimInstanceProxy::ApplyCrouch(FPoseContext& Output, float Alpha) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const auto Find = [&Bones](const TCHAR* Name) { return FindBone(Bones, Name); };
	const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
	const FCompactPoseBoneIndex SpineLow = Find(TEXT("spine_01"));
	const FCompactPoseBoneIndex SpineHigh = Find(TEXT("spine_04"));
	const FCompactPoseBoneIndex Legs[2][3] = {
		{ Find(TEXT("thigh_l")), Find(TEXT("calf_l")), Find(TEXT("foot_l")) },
		{ Find(TEXT("thigh_r")), Find(TEXT("calf_r")), Find(TEXT("foot_r")) }
	};
	if (Pelvis.GetInt() == INDEX_NONE || SpineLow.GetInt() == INDEX_NONE || SpineHigh.GetInt() == INDEX_NONE || Legs[0][2].GetInt() == INDEX_NONE || Legs[1][2].GetInt() == INDEX_NONE)
	{
		return;
	}

	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);

	// Remember where the feet are, sink the hips, then bend the knees so the feet stay there.
	const FTransform Feet[2] = { Pose.GetComponentSpaceTransform(Legs[0][2]), Pose.GetComponentSpaceTransform(Legs[1][2]) };
	FTransform PelvisTransform = Pose.GetComponentSpaceTransform(Pelvis);
	PelvisTransform.AddToTranslation(FVector(0.0, -5.0, -CrouchPelvisDrop) * Alpha);	// The mannequin faces +Y in component space.
	Pose.SetComponentSpaceTransform(Pelvis, PelvisTransform);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		FTransform Thigh = Pose.GetComponentSpaceTransform(Legs[Side][0]);
		FTransform Calf = Pose.GetComponentSpaceTransform(Legs[Side][1]);
		FTransform Foot = Pose.GetComponentSpaceTransform(Legs[Side][2]);
		// Knees point forwards and slightly outwards.
		const double Outward = Thigh.GetLocation().X >= 0.0 ? 22.0 : -22.0;
		const FVector KneeTarget = Calf.GetLocation() + FVector(Outward, 90.0, 10.0);
		AnimationCore::SolveTwoBoneIK(Thigh, Calf, Foot, KneeTarget, Feet[Side].GetLocation(), false, 1.0, 1.0);
		Foot.SetRotation(Feet[Side].GetRotation());

		TArray<FBoneTransform, TInlineAllocator<3>> Solved;
		Solved.Emplace(Legs[Side][0], Thigh);
		Solved.Emplace(Legs[Side][1], Calf);
		Solved.Emplace(Legs[Side][2], Foot);
		Pose.SafeSetCSBoneTransforms(Solved);
	}

	// Lean the torso over the knees and straighten up again above, which lowers the head without tilting the weapon.
	const auto Rotate = [&Pose](FCompactPoseBoneIndex Bone, double Degrees)
	{
		FTransform Transform = Pose.GetComponentSpaceTransform(Bone);
		Transform.SetRotation(FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Degrees)) * Transform.GetRotation());
		TArray<FBoneTransform, TInlineAllocator<1>> Rotated;
		Rotated.Emplace(Bone, Transform);
		Pose.SafeSetCSBoneTransforms(Rotated);
	};
	Rotate(SpineLow, -CrouchLeanDegrees * Alpha);
	Rotate(SpineHigh, CrouchLeanDegrees * Alpha);

	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
	Output.Pose.NormalizeRotations();
}

void FTacAnimInstanceProxy::ApplyStrike(FPoseContext& Output) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Upper = FindBone(Bones, TEXT("upperarm_r"));
	if (Upper.GetInt() == INDEX_NONE)
	{
		return;
	}
	// Same phases as the first-person stroke: ready, cut when the blade lands, follow through, back.
	const FTacPoseInputs::FStrike& Strike = Inputs.Strike;
	const float W = Strike.WindUp;
	const float T = Strike.Time;
	const float Cut = FMath::SmoothStep(W - 0.05f, W + 0.05f, T);
	const float Ready = FMath::SmoothStep(0.f, W, T) * (1.f - Cut);
	const float Follow = Cut * (1.f - FMath::SmoothStep(W + 0.12f, W + 0.4f, T));

	// The mannequin faces +Y in component space; +X is its left. Positive yaw about Z swings the arm to the right.
	double Yaw = 0.0;
	double Pitch = 0.0;
	FVector Push = FVector::ZeroVector;
	if (Strike.bThrust)
	{
		Yaw = 6.0 * Ready;
		Pitch = 22.0 * Ready - 12.0 * Follow;
		Push = FVector(0.0, -6.0 * Ready + 14.0 * Follow, 2.0 * Ready - 3.0 * Follow);
	}
	else
	{
		Yaw = Strike.Side * (26.0 * Ready - 50.0 * Follow);
		Pitch = 20.0 * Ready - 16.0 * Follow;
		Push = FVector(0.0, 5.0 * Follow, 0.0);
	}
	const FQuat Swing = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Yaw)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Pitch));

	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);
	FTransform Arm = Pose.GetComponentSpaceTransform(Upper);
	// Turn the whole arm about the shoulder; the forearm, hand and blade follow as children.
	Arm.SetRotation(Swing * Arm.GetRotation());
	Arm.AddToTranslation(Push);
	TArray<FBoneTransform, TInlineAllocator<1>> Swung;
	Swung.Emplace(Upper, Arm);
	Pose.SafeSetCSBoneTransforms(Swung);
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
	Output.Pose.NormalizeRotations();
}

void FTacAnimInstanceProxy::ApplySupportHand(FPoseContext& Output, float Alpha) const
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FCompactPoseBoneIndex Carrier = FindBone(Bones, Inputs.Support.Bone);
	const FCompactPoseBoneIndex Upper = FindBone(Bones, TEXT("upperarm_l"));
	const FCompactPoseBoneIndex Lower = FindBone(Bones, TEXT("lowerarm_l"));
	const FCompactPoseBoneIndex Hand = FindBone(Bones, TEXT("hand_l"));
	const FCompactPoseBoneIndex Index = FindBone(Bones, TEXT("index_01_l"));
	const FCompactPoseBoneIndex Pinky = FindBone(Bones, TEXT("pinky_01_l"));
	for (const FCompactPoseBoneIndex Bone : { Carrier, Upper, Lower, Hand, Index, Pinky })
	{
		if (Bone.GetInt() == INDEX_NONE)
		{
			return;		// Fingers are stripped on the server and on distant levels of detail.
		}
	}

	FCSPose<FCompactPose> Pose;
	Pose.InitPose(Output.Pose);
	const FTransform Weapon = Inputs.Support.WeaponToBone * Pose.GetComponentSpaceTransform(Carrier);
	const FVector Target = Weapon.TransformPosition(Inputs.Support.Point);

	// Measuring the palm from the knuckles avoids any assumption about the axes of the hand bone.
	const FVector Wrist = Pose.GetComponentSpaceTransform(Hand).GetLocation();
	const FVector IndexBase = Pose.GetComponentSpaceTransform(Index).GetLocation();
	const FVector PinkyBase = Pose.GetComponentSpaceTransform(Pinky).GetLocation();
	const FVector Knuckles = (IndexBase + PinkyBase) * 0.5;
	const FVector PalmNormal = FVector::CrossProduct(Knuckles - Wrist, PinkyBase - IndexBase).GetSafeNormal();
	const FQuat Roll(Weapon.GetUnitAxis(EAxis::X), FMath::DegreesToRadians(SupportHandRollDegrees * Alpha));
	const FVector WristToContact = Roll.RotateVector((Knuckles - Wrist) * 0.8 + PalmNormal * PalmThickness);
	const FVector Goal = FMath::Lerp(Wrist, Target - WristToContact, static_cast<double>(Alpha));

	FTransform UpperTransform = Pose.GetComponentSpaceTransform(Upper);
	FTransform LowerTransform = Pose.GetComponentSpaceTransform(Lower);
	FTransform HandTransform = Pose.GetComponentSpaceTransform(Hand);
	const FQuat HandRotation = Roll * HandTransform.GetRotation();
	// Keep the elbow in the plane it bends in already.
	const FVector Elbow = LowerTransform.GetLocation();
	const FVector Pole = Elbow + (Elbow - (UpperTransform.GetLocation() + Wrist) * 0.5).GetSafeNormal() * 40.0;
	AnimationCore::SolveTwoBoneIK(UpperTransform, LowerTransform, HandTransform, Pole, Goal, false, 1.0, 1.0);
	HandTransform.SetRotation(HandRotation);

	TArray<FBoneTransform, TInlineAllocator<3>> Solved;
	Solved.Emplace(Upper, UpperTransform);
	Solved.Emplace(Lower, LowerTransform);
	Solved.Emplace(Hand, HandTransform);
	Pose.SafeSetCSBoneTransforms(Solved);

	// Lay the thumb along the fore-end instead of leaving it up in the air.
	const FCompactPoseBoneIndex ThumbBase = FindBone(Bones, TEXT("thumb_01_l"));
	const FCompactPoseBoneIndex ThumbTip = FindBone(Bones, TEXT("thumb_03_l"));
	if (ThumbBase.GetInt() != INDEX_NONE && ThumbTip.GetInt() != INDEX_NONE)
	{
		FTransform Thumb = Pose.GetComponentSpaceTransform(ThumbBase);
		const FVector Current = (Pose.GetComponentSpaceTransform(ThumbTip).GetLocation() - Thumb.GetLocation()).GetSafeNormal();
		const FVector Wanted = Weapon.TransformVectorNoScale(ThumbDirection.GetSafeNormal());
		Thumb.SetRotation(FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(Current, Wanted), static_cast<double>(Alpha)) * Thumb.GetRotation());
		TArray<FBoneTransform, TInlineAllocator<1>> Laid;
		Laid.Emplace(ThumbBase, Thumb);
		Pose.SafeSetCSBoneTransforms(Laid);
	}
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPosesSafe(Pose, Output.Pose);
	Output.Pose.NormalizeRotations();
}

// ---------------------------------------------------------------------------------------------------------------------
// Game thread
// ---------------------------------------------------------------------------------------------------------------------

FAnimInstanceProxy* UTacAnimInstance::CreateAnimInstanceProxy()
{
	return new FTacAnimInstanceProxy(this);
}

void UTacAnimInstance::SetSupportGrip(const UTacWeaponDefinition& Weapon)
{
	Inputs.Support = FTacSupportGrip();
	const USkeletalMesh* Mesh = GetSkelMeshComponent() ? GetSkelMeshComponent()->GetSkeletalMeshAsset() : nullptr;
	const USkeletalMeshSocket* Socket = Mesh ? Mesh->FindSocket(ATacWeapon::GripSocket) : nullptr;
	if (!Socket || !Weapon.Animations || !Weapon.Animations->Idle || Weapon.Presentation.SupportPoint.IsNearlyZero())
	{
		return;
	}
	Inputs.Support.bEnabled = true;
	Inputs.Support.Bone = Socket->BoneName;
	Inputs.Support.WeaponToBone = FTransform(GetGripAlignment(*Mesh, *Weapon.Animations->Idle, ATacWeapon::GripSocket)) * Socket->GetSocketLocalTransform();
	Inputs.Support.Point = Weapon.Presentation.SupportPoint;
}

void UTacAnimInstance::PlayAction(ETacBodyAction Action, UAnimSequence* Clip, float Duration, float Weight)
{
	if (!Clip)
	{
		return;
	}
	const int32 Index = static_cast<int32>(Action);
	ActionClips[Index] = Clip;

	FActionState& State = Actions[Index];
	State.Clip = Clip;
	State.Time = 0.f;
	State.Rate = Duration > 0.f ? Clip->GetPlayLength() / Duration : 1.f;
	State.MaxWeight = FMath::Clamp(Weight, 0.f, 1.f);
	State.bActive = true;
}

void UTacAnimInstance::PlayStrike(bool bThrust, float WindUp)
{
	StrikeState.Side = bThrust ? StrikeState.Side : -StrikeState.Side;
	StrikeState.Time = 0.f;
	StrikeState.WindUp = FMath::Max(0.05f, WindUp);
	StrikeState.bThrust = bThrust;
}

void UTacAnimInstance::StopAction(ETacBodyAction Action)
{
	Actions[static_cast<int32>(Action)].bActive = false;
}

void UTacAnimInstance::PlayDeath(UAnimSequence* Clip)
{
	DeathClip = Clip;
	DeathTime = 0.f;
	for (FActionState& State : Actions)
	{
		State.bActive = false;
	}
}

void UTacAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	Inputs.Base.Reset();
	Inputs.bFirstPerson = bFirstPerson;
	if (!AnimationSet)
	{
		return;
	}

	IdleTime += DeltaSeconds;
	Inputs.Base.Add({ AnimationSet->Idle, WrapTime(IdleTime, AnimationSet->Idle ? AnimationSet->Idle->GetPlayLength() : 0.f), 1.f });
	if (!bFirstPerson)
	{
		UpdateLocomotion(DeltaSeconds);
	}
	UpdateActions(DeltaSeconds);

	Inputs.Death = FTacPoseInputs::FClip();
	if (DeathClip)
	{
		DeathTime += DeltaSeconds;
		// Stop just short of the end: sampling exactly at the length of a looping clip would wrap to its first frame.
		Inputs.Death = { DeathClip, FMath::Min(DeathTime, DeathClip->GetPlayLength() - 0.02f), FMath::Clamp(DeathTime / 0.12f, 0.f, 1.f) };
	}
}

void UTacAnimInstance::UpdateLocomotion(float DeltaSeconds)
{
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (!Character)
	{
		return;
	}

	const FVector LocalVelocity = Character->GetActorRotation().UnrotateVector(Character->GetVelocity());
	const float Speed = static_cast<float>(LocalVelocity.Size2D());
	const bool bFalling = Character->GetCharacterMovement()->IsFalling();

	SmoothedSpeed = FMath::FInterpTo(SmoothedSpeed, Speed, DeltaSeconds, 14.f);
	if (Speed > LocomotionDeadZone)
	{
		const float Direction = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(LocalVelocity.Y), static_cast<float>(LocalVelocity.X)));
		SmoothedDirection = FRotator::NormalizeAxis(SmoothedDirection + FMath::FindDeltaAngleDegrees(SmoothedDirection, Direction) * FMath::Min(1.f, DeltaSeconds * 14.f));
	}
	FallAlpha = FMath::FInterpTo(FallAlpha, bFalling ? 1.f : 0.f, DeltaSeconds, bFalling ? 10.f : 16.f);
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, Character->IsCrouched() ? 1.f : 0.f, DeltaSeconds, 14.f);
	Inputs.CrouchAlpha = CrouchAlpha;

	// Weights: idle -> walk -> jog by speed, neighbouring directions by angle.
	const FTacLocomotionSet& Walk = AnimationSet->Walk;
	const FTacLocomotionSet& Jog = AnimationSet->Jog;
	const float MoveAlpha = FMath::Clamp((SmoothedSpeed - LocomotionDeadZone) / 60.f, 0.f, 1.f);
	const float JogAlpha = FMath::Clamp((SmoothedSpeed - Walk.AuthoredSpeed) / FMath::Max(Jog.AuthoredSpeed - Walk.AuthoredSpeed, 1.f), 0.f, 1.f);

	if (MoveAlpha > 0.f)
	{
		const float Octants = FMath::Fmod(SmoothedDirection + 360.f, 360.f) / 45.f;
		const int32 LowerOctant = FMath::FloorToInt(Octants);
		const float DirectionAlpha = Octants - LowerOctant;

		// One shared stride phase keeps the feet of all blended clips in sync.
		const UAnimSequence* Reference = JogAlpha > 0.5f ? Jog.GetDirectional(LowerOctant) : Walk.GetDirectional(LowerOctant);
		const float AuthoredSpeed = FMath::Lerp(Walk.AuthoredSpeed, Jog.AuthoredSpeed, JogAlpha);
		if (Reference)
		{
			StridePhase = FMath::Frac(StridePhase + DeltaSeconds * (SmoothedSpeed / FMath::Max(AuthoredSpeed, 1.f)) / Reference->GetPlayLength());
		}

		Inputs.Base[0].Weight = 1.f - MoveAlpha;
		const auto AddClip = [this](const UAnimSequence* Clip, float Weight)
		{
			if (Clip && Weight > 0.01f)
			{
				Inputs.Base.Add({ Clip, StridePhase * Clip->GetPlayLength(), Weight });
			}
		};
		AddClip(Walk.GetDirectional(LowerOctant), MoveAlpha * (1.f - JogAlpha) * (1.f - DirectionAlpha));
		AddClip(Walk.GetDirectional(LowerOctant + 1), MoveAlpha * (1.f - JogAlpha) * DirectionAlpha);
		AddClip(Jog.GetDirectional(LowerOctant), MoveAlpha * JogAlpha * (1.f - DirectionAlpha));
		AddClip(Jog.GetDirectional(LowerOctant + 1), MoveAlpha * JogAlpha * DirectionAlpha);
	}

	if (AnimationSet->FallLoop && FallAlpha > 0.01f)
	{
		for (FTacPoseInputs::FClip& Clip : Inputs.Base)
		{
			Clip.Weight *= 1.f - FallAlpha;
		}
		Inputs.Base.Add({ AnimationSet->FallLoop, WrapTime(IdleTime, AnimationSet->FallLoop->GetPlayLength()), FallAlpha });
	}

	const float Pitch = static_cast<float>(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Pitch));
	Inputs.Aim = { Pitch >= 0.f ? AnimationSet->AimUp : AnimationSet->AimDown, 0.f, FMath::Clamp(FMath::Abs(Pitch) / AimPoseAngle, 0.f, 1.f) };
}

void UTacAnimInstance::UpdateActions(float DeltaSeconds)
{
	const auto Advance = [this, DeltaSeconds](ETacBodyAction Action, float BlendIn, float BlendOut) -> FTacPoseInputs::FClip
	{
		FActionState& State = Actions[static_cast<int32>(Action)];
		if (!State.Clip)
		{
			return FTacPoseInputs::FClip();
		}
		const float Length = State.Clip->GetPlayLength();
		State.Time = FMath::Min(State.Time + DeltaSeconds * State.Rate, Length - 0.01f);

		// Start blending out early enough to be gone when the clip ends.
		const float Remaining = (Length - 0.01f - State.Time) / FMath::Max(State.Rate, 0.01f);
		const bool bWanted = State.bActive && Remaining > BlendOut;
		const float Rate = bWanted ? 1.f / FMath::Max(BlendIn, 0.001f) : 1.f / FMath::Max(BlendOut, 0.001f);
		State.Weight = FMath::FInterpConstantTo(State.Weight, bWanted ? 1.f : 0.f, DeltaSeconds, Rate);
		if (State.Weight <= 0.f && !bWanted)
		{
			State.bActive = false;
			State.Clip = nullptr;
			return FTacPoseInputs::FClip();
		}
		return { State.Clip, State.Time, FMath::SmoothStep(0.f, 1.f, State.Weight) * State.MaxWeight };
	};

	Inputs.Fire = Advance(ETacBodyAction::Fire, 0.f, 0.12f);
	if (StrikeState.Time >= 0.f)
	{
		StrikeState.Time += DeltaSeconds;
		if (StrikeState.Time > StrikeState.WindUp + 0.4f)
		{
			StrikeState.Time = -1.f;
		}
	}
	Inputs.Strike = StrikeState;
	Inputs.HitReact = Advance(ETacBodyAction::HitReact, 0.04f, 0.2f);

	// Only one of them plays at a time in practice; the strongest wins while they cross-fade.
	const FTacPoseInputs::FClip Candidates[] = {
		Advance(ETacBodyAction::Reload, 0.12f, 0.2f),
		Advance(ETacBodyAction::Equip, 0.05f, 0.2f),
		Advance(ETacBodyAction::Throw, 0.06f, 0.18f),
		Advance(ETacBodyAction::Strike, 0.04f, 0.16f)
	};
	Inputs.UpperBody = FTacPoseInputs::FClip();
	for (const FTacPoseInputs::FClip& Candidate : Candidates)
	{
		if (Candidate.Weight > Inputs.UpperBody.Weight)
		{
			Inputs.UpperBody = Candidate;
		}
	}
}

FTransform UTacAnimInstance::GetNeutralSocketTransform(const USkeletalMesh& Mesh, const UAnimSequence& Idle, FName SocketName)
{
	const USkeletalMeshSocket* Socket = Mesh.FindSocket(SocketName);
	const FReferenceSkeleton& MeshSkeleton = Mesh.GetRefSkeleton();
	const USkeleton* Skeleton = Mesh.GetSkeleton();
	if (!Skeleton)
	{
		return FTransform::Identity;
	}

	FTransform Result = Socket ? Socket->GetSocketLocalTransform() : FTransform::Identity;
	for (int32 Bone = MeshSkeleton.FindBoneIndex(Socket ? Socket->BoneName : SocketName); Bone != INDEX_NONE; Bone = MeshSkeleton.GetParentIndex(Bone))
	{
		FTransform Local = MeshSkeleton.GetRefBonePose()[Bone];
		const int32 SkeletonBone = Skeleton->GetReferenceSkeleton().FindBoneIndex(MeshSkeleton.GetBoneName(Bone));
		if (SkeletonBone != INDEX_NONE && MeshSkeleton.GetParentIndex(Bone) != INDEX_NONE)
		{
			FTransform Animated = Local;
			Idle.GetBoneTransform(Animated, FSkeletonPoseBoneIndex(SkeletonBone), FAnimExtractContext(0.0), false);
			Local.SetRotation(Animated.GetRotation());
		}
		Result = Result * Local;
	}
	return Result;
}

FQuat UTacAnimInstance::GetGripAlignment(const USkeletalMesh& Mesh, const UAnimSequence& Idle, FName SocketName)
{
	// The mannequin faces +Y in component space, weapons face +X in their own.
	const FQuat Straight(FVector::ZAxisVector, UE_DOUBLE_HALF_PI);
	return GetNeutralSocketTransform(Mesh, Idle, SocketName).GetRotation().Inverse() * Straight;
}
