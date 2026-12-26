#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"

class AActor;
class UWorld;
class UPrimitiveComponent;
class UTacFirearmDefinition;

/** One thing a bullet touched on its way. */
struct FTacBulletImpact
{
	bool bCharacter = false;
	bool bExit = false;						// Exit wound in a wall, cosmetic only.
	TWeakObjectPtr<AActor> Actor;
	TWeakObjectPtr<UPrimitiveComponent> Component;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
	EPhysicalSurface Surface = SurfaceType_Default;
	ETacHitRegion Region = ETacHitRegion::None;
	/** Damage after range falloff, penetration loss and region multiplier; before armour. Characters only. */
	float Damage = 0.f;
	bool bThroughWall = false;
};

struct FTacBulletQuery
{
	const UWorld* World = nullptr;
	const UTacFirearmDefinition* Definition = nullptr;
	FVector Start = FVector::ZeroVector;
	FVector Direction = FVector::ForwardVector;
	const AActor* Shooter = nullptr;
	/** Server time to rewind characters to. Negative = current pose (cosmetic client simulation). */
	double RewindTime = -1.0;
};

/**
 * Hitscan solver shared by server and clients. The server passes a rewind time and applies the damage; clients use
 * it without one to draw tracers and impacts. It never modifies the world.
 */
namespace TacBallistics
{
	/** Fills OutImpacts in travel order and returns the point where the bullet stopped. */
	FPSGAME_API FVector SolveBullet(const FTacBulletQuery& Query, TArray<FTacBulletImpact>& OutImpacts);

	/** Thickness of a component along a ray that enters it at EntryPoint. Returns false if it exceeds MaxDepth. */
	FPSGAME_API bool FindExit(UPrimitiveComponent& Component, const FVector& EntryPoint, const FVector& Direction, float MaxDepth,
		FVector& OutExit, FVector& OutNormal);
}
