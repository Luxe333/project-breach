#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TacFootstepComponent.generated.h"

/**
 * Footsteps by distance travelled.
 *
 * Clients play them for every character, so what a player hears depends on real movement and not on animation
 * notifies. The server runs the same logic without sound to tell bots about noise.
 */
UCLASS(ClassGroup = (Tactical))
class FPSGAME_API UTacFootstepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacFootstepComponent();

	void PlayJump();
	void PlayLanding(float FallSpeed);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Step();
	EPhysicalSurface FindSurface() const;

	float Distance = 0.f;
	bool bWasFalling = false;
};
