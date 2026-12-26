#include "Equipment/TacTossMovement.h"

namespace
{
	/** Steepest surface something can lie on: about 50 degrees. */
	constexpr double MinFloorNormal = 0.64;
	constexpr double PushOffSpeed = 60.0;
}

void UTacTossMovement::StopSimulating(const FHitResult& HitResult)
{
	if (HitResult.bBlockingHit && HitResult.ImpactNormal.Z < MinFloorNormal)
	{
		Velocity = HitResult.ImpactNormal * PushOffSpeed;
		return;
	}
	Super::StopSimulating(HitResult);
}
