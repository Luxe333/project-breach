#pragma once

#include "CoreMinimal.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "TacTossMovement.generated.h"

/**
 * Flight of everything that is thrown or dropped: utility, weapons, the Breach Core.
 *
 * The engine's component comes to rest as soon as a bounce is slow enough, no matter what was touched. A weapon that
 * gently meets a wall would hang in the air. This one only ever comes to rest on something that can carry it.
 */
UCLASS()
class FPSGAME_API UTacTossMovement : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	virtual void StopSimulating(const FHitResult& HitResult) override;
};
