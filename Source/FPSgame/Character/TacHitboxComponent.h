#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TacTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "TacHitboxComponent.generated.h"

class USkeletalMeshComponent;

struct FTacHitboxHit
{
	TWeakObjectPtr<AActor> Actor;
	ETacHitRegion Region = ETacHitRegion::None;
	FVector Point = FVector::ZeroVector;
	FVector Normal = FVector::UpVector;
	float Distance = 0.f;
	/** Distance at which the ray leaves the body, used to continue a penetrating bullet behind it. */
	float ExitDistance = 0.f;
};

/** World-space capsules of a character at one instant. */
struct FTacHitboxFrame
{
	double Time = 0.0;
	FVector Center = FVector::ZeroVector;
	float BoundingRadius = 0.f;
	/** Start and end point of every hitbox, relative to Center to keep float precision anywhere on the map. */
	TArray<FVector3f, TInlineAllocator<32>> Points;

	/** Movement at that instant; used to sanity check the accuracy state a client claims for its shot. */
	float Speed2D = 0.f;
	bool bAirborne = false;
	bool bCrouched = false;
};

/**
 * Damage volumes of a character plus, on the server, a short history of where they were.
 *
 * Bullets never collide with the physics capsule or the mesh. They are tested analytically against these capsules:
 * at the current pose for cosmetic client effects, and at the rewound pose for the authoritative result.
 */
UCLASS(ClassGroup = (Tactical), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UTacHitboxComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacHitboxComponent();

	void SetMesh(USkeletalMeshComponent* InMesh);

	/** Dead characters stop blocking bullets. */
	void SetHittable(bool bInHittable) { bHittable = bInHittable; }
	bool IsHittable() const { return bHittable; }

	/** Casts against the pose at WorldTime (clamped to the recorded history). */
	bool Raycast(double WorldTime, const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const;

	/** Casts against the pose right now. */
	bool RaycastCurrent(const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const;

	/** Builds a frame from the current bone transforms. */
	void CaptureFrame(FTacHitboxFrame& OutFrame) const;

	/** Interpolated historical frame. Falls back to the current pose when there is no history. */
	void GetFrameAt(double WorldTime, FTacHitboxFrame& OutFrame) const;

	/** Lowest horizontal speed within the window ending now. Used to accept a client's "I had already stopped" claim. */
	float GetMinRecentSpeed(double Window) const;
	bool WasRecentlyGrounded(double Window) const;
	bool WasRecentlyCrouched(double Window) const;

	/** Exposed for tests: inserts a hand-made frame into the history. */
	void PushFrame(FTacHitboxFrame&& Frame);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Ray against a capsule. Returns entry and exit distances along the ray. Public for tests. */
	static bool RayCapsule(const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, double Radius,
		double& OutEntry, double& OutExit);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool RaycastFrame(const FTacHitboxFrame& Frame, const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Oldest first. */
	TArray<FTacHitboxFrame> History;

	bool bHittable = true;
};

/** Registry of all hitbox components, so a bullet does not have to search the world for characters. */
UCLASS()
class FPSGAME_API UTacHitboxSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(UTacHitboxComponent* Component) { Components.AddUnique(Component); }
	void Unregister(UTacHitboxComponent* Component) { Components.RemoveSwap(Component); }

	/**
	 * Closest character hit by a ray segment.
	 * @param RewindTime	Server time to evaluate, or a negative value for the current pose.
	 */
	bool Raycast(double RewindTime, const FVector& Start, const FVector& Direction, float Length,
		TConstArrayView<const AActor*> IgnoredActors, FTacHitboxHit& OutHit) const;

private:
	TArray<TWeakObjectPtr<UTacHitboxComponent>> Components;
};
