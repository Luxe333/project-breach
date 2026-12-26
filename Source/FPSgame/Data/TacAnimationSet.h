#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TacAnimationSet.generated.h"

class UAnimSequence;

/** Eight-way locomotion set. Order matches FTacLocomotionSet::GetDirectional. */
USTRUCT(BlueprintType)
struct FTacLocomotionSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> Forward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> ForwardRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> Right;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> BackwardRight;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> Backward;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> BackwardLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> Left;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<UAnimSequence> ForwardLeft;

	/** Ground speed the clips were authored at. Playback is scaled so feet do not slide. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Locomotion", meta = (Units = "cm/s"))
	float AuthoredSpeed = 300.f;

	/** Clockwise from forward in 45 degree steps. */
	UAnimSequence* GetDirectional(int32 Octant) const
	{
		UAnimSequence* const Clips[8] = { Forward, ForwardRight, Right, BackwardRight, Backward, BackwardLeft, Left, ForwardLeft };
		return Clips[((Octant % 8) + 8) % 8];
	}
};

/** Every clip a weapon family needs. One asset per stance; weapons reference the set they use. */
UCLASS(BlueprintType)
class FPSGAME_API UTacAnimationSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	TObjectPtr<UAnimSequence> Idle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	FTacLocomotionSet Walk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Base")
	FTacLocomotionSet Jog;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Air")
	TObjectPtr<UAnimSequence> FallLoop;

	/** Mesh-space additive poses for looking up and down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	TObjectPtr<UAnimSequence> AimUp;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	TObjectPtr<UAnimSequence> AimDown;

	/** Mesh-space additive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UAnimSequence> Fire;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UAnimSequence> Reload;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UAnimSequence> Equip;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UAnimSequence> Throw;

	/** Quick blade strikes, alternated. Upper body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TArray<TObjectPtr<UAnimSequence>> Slash;

	/** Committed blade strike. Upper body. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Actions")
	TObjectPtr<UAnimSequence> Thrust;

	/** Local-space additives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TArray<TObjectPtr<UAnimSequence>> HitFront;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TArray<TObjectPtr<UAnimSequence>> HitBack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TArray<TObjectPtr<UAnimSequence>> DeathFront;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TArray<TObjectPtr<UAnimSequence>> DeathBack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TObjectPtr<UAnimSequence> DeathLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reactions")
	TObjectPtr<UAnimSequence> DeathRight;
};
