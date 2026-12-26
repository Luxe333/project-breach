#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Core/TacTypes.h"
#include "TacHitboxSet.generated.h"

/** Capsule between two bones (or along a local axis of one bone). */
USTRUCT(BlueprintType)
struct FTacHitboxDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox")
	FName StartBone;

	/** Offset from StartBone in its local space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox")
	FVector StartOffset = FVector::ZeroVector;

	/** None = same bone as StartBone. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox")
	FName EndBone;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox")
	FVector EndOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox", meta = (Units = "cm"))
	float Radius = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitbox")
	ETacHitRegion Region = ETacHitRegion::Chest;
};

/**
 * Damage volumes of a skeleton. Every character uses the same set regardless of faction, so neither side has a
 * smaller target. The defaults fit the UE5 mannequin skeleton.
 */
UCLASS(BlueprintType)
class FPSGAME_API UTacHitboxSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTacHitboxSet();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hitboxes")
	TArray<FTacHitboxDefinition> Hitboxes;
};
