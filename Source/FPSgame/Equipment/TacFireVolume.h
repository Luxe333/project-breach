#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TacFireVolume.generated.h"

class UAudioComponent;
class UNiagaraComponent;
class UTacThrowableDefinition;

/**
 * Burning floor. Spreads across connected ground from the burst point, hurts everyone standing in it and is put out
 * by smoke. The cells are derived from the replicated origin on every machine, like the smoke volume.
 */
UCLASS()
class FPSGAME_API ATacFireVolume : public AActor
{
	GENERATED_BODY()

public:
	ATacFireVolume();

	static constexpr double CellSize = 80.0;

	/** Authority only, before FinishSpawning. */
	void InitializeFire(const UTacThrowableDefinition* InDefinition);

	/** Is this ground position burning? Also used by bots to avoid the area. */
	bool IsBurning(const FVector& FeetLocation) const;

	int32 GetCellCount() const { return Cells.Num(); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	struct FCell
	{
		FIntPoint Coord = FIntPoint::ZeroValue;
		FVector Ground = FVector::ZeroVector;
		float IgniteTime = 0.f;
		bool bExtinguished = false;
	};

	void Spread();
	void UpdateFire();
	void UpdateVisuals(float Age, int32 NumBurning);
	void StopVisuals();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastExtinguished();

	UPROPERTY(Replicated)
	TObjectPtr<const UTacThrowableDefinition> Definition;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UNiagaraComponent>> Flames;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> LoopAudio;

	TArray<FCell> Cells;
	double StartTime = 0.0;
	int32 NumVisualized = 0;
	FTimerHandle UpdateTimer;
};
