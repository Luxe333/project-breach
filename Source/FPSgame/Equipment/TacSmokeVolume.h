#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "TacSmokeVolume.generated.h"

class UAudioComponent;
class UInstancedStaticMeshComponent;

/**
 * Smoke that fills the space it is released in.
 *
 * The cloud is a set of grid cells found by a flood fill through open space, so it pours around corners and never
 * leaks through walls. Server and clients run the same fill from the same replicated origin against the same static
 * geometry, which means the cloud costs no bandwidth and everybody is blocked by exactly the same cells.
 */
UCLASS()
class FPSGAME_API ATacSmokeVolume : public AActor
{
	GENERATED_BODY()

public:
	ATacSmokeVolume();

	static constexpr double CellSize = 95.0;

	/** Authority only, before FinishSpawning. */
	void InitializeSmoke(float InDuration, float InRadius);

	bool ContainsPoint(const FVector& Point) const;

	/** Length of the segment that lies inside the cloud, up to MaxNeeded. */
	double GetObscuredLength(const FVector& Start, const FVector& End, double MaxNeeded) const;

	/** Pushes the smoke aside for a moment, e.g. when a fragmentation charge goes off inside it. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastDisperse(FVector_NetQuantize Location, float InRadius, float InDuration);

	int32 GetCellCount() const { return Cells.Num(); }

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FCell
	{
		FIntVector Coord;
		FVector Center;
		/** Seconds after release at which the cell fills. Cells are sorted by it. */
		float FillTime = 0.f;
		/** Age until which the cell is blown clear. */
		float ClearedUntil = -1.f;
	};

	void FloodFill();
	float GetAge() const;
	float GetCellDensity(const FCell& Cell, float Age) const;
	const FCell* FindCell(const FVector& Point) const;
	void UpdateVisuals(float Age);

	UPROPERTY(VisibleAnywhere, Category = "Smoke")
	TObjectPtr<UInstancedStaticMeshComponent> Puffs;

	UPROPERTY(Replicated)
	float Duration = 16.f;

	UPROPERTY(Replicated)
	float Radius = 420.f;

	/** Server time of release, so late joiners see the correct remaining life. */
	UPROPERTY(Replicated)
	float ReleaseTime = 0.f;

	TArray<FCell> Cells;
	TMap<FIntVector, int32> CellLookup;
	float LastClearedUntil = -1.f;
};

/** Answers "can this be seen through smoke" for bots, damage statistics and the camera. */
UCLASS()
class FPSGAME_API UTacSmokeSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	void Register(ATacSmokeVolume* Volume) { Volumes.AddUnique(Volume); }
	void Unregister(ATacSmokeVolume* Volume) { Volumes.RemoveSwap(Volume); }

	bool IsPointInSmoke(const FVector& Point) const;

	/** True if enough smoke lies between two points to hide one from the other. */
	bool IsSegmentObscured(const FVector& Start, const FVector& End) const;

	/** Authority only. */
	void Disperse(const FVector& Location, float Radius, float Duration);

private:
	TArray<TWeakObjectPtr<ATacSmokeVolume>> Volumes;
};
