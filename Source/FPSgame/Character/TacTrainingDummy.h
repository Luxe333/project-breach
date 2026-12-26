#pragma once

#include "Character/TacCharacter.h"
#include "CoreMinimal.h"
#include "TacTrainingDummy.generated.h"

/**
 * Practice target. A full character without a controller, so it uses the real hitboxes, armour and death code.
 * Shows what each hit did and stands up again after a moment.
 */
UCLASS()
class FPSGAME_API ATacTrainingDummy : public ATacCharacter
{
	GENERATED_BODY()

public:
	explicit ATacTrainingDummy(const FObjectInitializer& ObjectInitializer);

	UPROPERTY(EditAnywhere, Category = "Dummy")
	ETacSide FactionLook = ETacSide::Defense;

	UPROPERTY(EditAnywhere, Category = "Dummy")
	bool bWearsArmor = false;

	UPROPERTY(EditAnywhere, Category = "Dummy", meta = (Units = "s"))
	float ReviveDelay = 2.f;

	/** Walks back and forth over this distance to train tracking. 0 = stands still. */
	UPROPERTY(EditAnywhere, Category = "Dummy", meta = (Units = "cm"))
	float PatrolDistance = 0.f;

	virtual FTacDamageResult ReceiveDamage(const FTacDamageInfo& Info, const FVector& HitPoint) override;
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;
	virtual void Die(const FTacDamageInfo& Info) override;

private:
	void StandUp();

	FVector Home = FVector::ZeroVector;
	float PatrolDirection = 1.f;
	FTimerHandle ReviveTimer;
};
