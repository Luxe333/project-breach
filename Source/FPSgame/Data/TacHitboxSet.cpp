#include "Data/TacHitboxSet.h"

UTacHitboxSet::UTacHitboxSet()
{
	const auto Add = [this](ETacHitRegion Region, float Radius, FName StartBone, FName EndBone,
		const FVector& StartOffset = FVector::ZeroVector, const FVector& EndOffset = FVector::ZeroVector)
	{
		FTacHitboxDefinition& Box = Hitboxes.AddDefaulted_GetRef();
		Box.Region = Region;
		Box.Radius = Radius;
		Box.StartBone = StartBone;
		Box.EndBone = EndBone;
		Box.StartOffset = StartOffset;
		Box.EndOffset = EndOffset;
	};

	// Spine and head bones of the mannequin point along +X.
	Add(ETacHitRegion::Head, 10.5f, TEXT("head"), NAME_None, FVector(2., 1., 0.), FVector(11., 2., 0.));
	Add(ETacHitRegion::Chest, 7.f, TEXT("neck_01"), TEXT("head"));
	Add(ETacHitRegion::Chest, 15.f, TEXT("spine_03"), TEXT("spine_05"), FVector::ZeroVector, FVector(6., 0., 0.));
	Add(ETacHitRegion::Chest, 8.5f, TEXT("upperarm_l"), TEXT("upperarm_r"));
	Add(ETacHitRegion::Abdomen, 14.f, TEXT("pelvis"), TEXT("spine_02"));
	Add(ETacHitRegion::Abdomen, 10.f, TEXT("thigh_l"), TEXT("thigh_r"));

	Add(ETacHitRegion::Arm, 5.8f, TEXT("upperarm_l"), TEXT("lowerarm_l"));
	Add(ETacHitRegion::Arm, 5.8f, TEXT("upperarm_r"), TEXT("lowerarm_r"));
	Add(ETacHitRegion::Arm, 4.8f, TEXT("lowerarm_l"), TEXT("hand_l"));
	Add(ETacHitRegion::Arm, 4.8f, TEXT("lowerarm_r"), TEXT("hand_r"));

	Add(ETacHitRegion::Leg, 8.8f, TEXT("thigh_l"), TEXT("calf_l"));
	Add(ETacHitRegion::Leg, 8.8f, TEXT("thigh_r"), TEXT("calf_r"));
	Add(ETacHitRegion::Leg, 6.5f, TEXT("calf_l"), TEXT("foot_l"));
	Add(ETacHitRegion::Leg, 6.5f, TEXT("calf_r"), TEXT("foot_r"));
	Add(ETacHitRegion::Leg, 5.f, TEXT("foot_l"), TEXT("ball_l"));
	Add(ETacHitRegion::Leg, 5.f, TEXT("foot_r"), TEXT("ball_r"));
}
