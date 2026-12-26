#include "Weapons/TacBallistics.h"

#include "Character/TacHitboxComponent.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Weapons/TacGunMath.h"

namespace
{
	/** Upper bound on surfaces and bodies one bullet can interact with. */
	constexpr int32 MaxSteps = 8;

	/** Gap used to step past a surface without hitting it again. */
	constexpr double SurfaceEpsilon = 0.2;

	/** Share of damage kept by passing through a body. */
	constexpr float BodyDamageRetention = 0.6f;

	/** Share of penetration power a body consumes. */
	constexpr float BodyPowerRetention = 0.5f;

	/** Share of damage lost just by entering a surface, whatever its thickness. */
	constexpr float EntryDamageLoss = 0.12f;
}

bool TacBallistics::FindExit(UPrimitiveComponent& Component, const FVector& EntryPoint, const FVector& Direction, float MaxDepth,
	FVector& OutExit, FVector& OutNormal)
{
	// Trace backwards from the far side. If the far point is still inside the solid, the wall is too thick.
	const FVector FarPoint = EntryPoint + Direction * (MaxDepth + SurfaceEpsilon);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TacFindExit), false);
	FHitResult Hit;
	if (!Component.LineTraceComponent(Hit, FarPoint, EntryPoint, Params) || Hit.bStartPenetrating)
	{
		return false;
	}
	OutExit = Hit.ImpactPoint;
	OutNormal = Hit.ImpactNormal;
	return true;
}

FVector TacBallistics::SolveBullet(const FTacBulletQuery& Query, TArray<FTacBulletImpact>& OutImpacts)
{
	OutImpacts.Reset();
	check(Query.World && Query.Definition);

	const FTacDamageProfile& Profile = Query.Definition->Damage;
	const UTacSurfaceLibrary& Surfaces = UTacContent::Get().GetSurfaces();
	const UTacHitboxSubsystem* Hitboxes = Query.World->GetSubsystem<UTacHitboxSubsystem>();

	TArray<const AActor*, TInlineAllocator<MaxSteps>> IgnoredCharacters;
	if (Query.Shooter)
	{
		IgnoredCharacters.Add(Query.Shooter);
	}

	FCollisionQueryParams WorldParams(SCENE_QUERY_STAT(TacBullet), false, Query.Shooter);
	WorldParams.bReturnPhysicalMaterial = true;

	FVector Position = Query.Start;
	float Travelled = 0.f;
	float Power = Profile.PenetrationDepth;
	float DamageScale = 1.f;
	bool bThroughWall = false;

	for (int32 Step = 0; Step < MaxSteps; ++Step)
	{
		const float Remaining = Profile.MaxRange - Travelled;
		if (Remaining <= 0.f || DamageScale < 0.05f)
		{
			break;
		}

		const FVector SegmentEnd = Position + Query.Direction * Remaining;
		FHitResult WorldHit;
		const bool bWorldHit = Query.World->LineTraceSingleByChannel(WorldHit, Position, SegmentEnd, TacCollision::Weapon, WorldParams);
		const float FreeLength = bWorldHit ? WorldHit.Distance : Remaining;

		// Bodies in front of the next wall.
		FTacHitboxHit BodyHit;
		if (Hitboxes && Hitboxes->Raycast(Query.RewindTime, Position, Query.Direction, FreeLength, IgnoredCharacters, BodyHit))
		{
			FTacBulletImpact& Impact = OutImpacts.AddDefaulted_GetRef();
			Impact.bCharacter = true;
			Impact.Actor = BodyHit.Actor;
			Impact.Point = BodyHit.Point;
			Impact.Normal = BodyHit.Normal;
			Impact.Surface = TacSurface::Flesh;
			Impact.Region = BodyHit.Region;
			Impact.bThroughWall = bThroughWall;
			Impact.Damage = Profile.BaseDamage * DamageScale
				* TacGunMath::GetRangeFactor(Profile, Travelled + BodyHit.Distance)
				* TacGunMath::GetRegionMultiplier(Profile, BodyHit.Region);

			DamageScale *= BodyDamageRetention;
			Power *= BodyPowerRetention;
			IgnoredCharacters.Add(BodyHit.Actor.Get());
			if (Power < 1.f)
			{
				return BodyHit.Point;
			}
			// Continue from the same position: the next iteration finds whatever is behind this body.
			continue;
		}

		if (!bWorldHit)
		{
			return SegmentEnd;
		}

		const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(WorldHit.PhysMaterial.Get());
		FTacBulletImpact& Entry = OutImpacts.AddDefaulted_GetRef();
		Entry.Actor = WorldHit.GetActor();
		Entry.Component = WorldHit.GetComponent();
		Entry.Point = WorldHit.ImpactPoint;
		Entry.Normal = WorldHit.ImpactNormal;
		Entry.Surface = Surface;
		Entry.bThroughWall = bThroughWall;

		const FTacSurfaceResponse& Response = Surfaces.Find(Surface);
		UPrimitiveComponent* Component = WorldHit.GetComponent();
		if (!Component || Power < 1.f || Response.PenetrationResistance >= 100.f)
		{
			return WorldHit.ImpactPoint;
		}

		const float MaxDepth = Power / FMath::Max(Response.PenetrationResistance, 0.01f);
		FVector ExitPoint;
		FVector ExitNormal;
		if (!FindExit(*Component, WorldHit.ImpactPoint, Query.Direction, MaxDepth, ExitPoint, ExitNormal))
		{
			return WorldHit.ImpactPoint;
		}

		const float Thickness = static_cast<float>(FVector::Dist(WorldHit.ImpactPoint, ExitPoint));
		Power -= Thickness * Response.PenetrationResistance;
		DamageScale *= (1.f - EntryDamageLoss) * FMath::Max(0.f, 1.f - Thickness * Response.DamageLossPerCm);
		bThroughWall = true;

		FTacBulletImpact& Exit = OutImpacts.AddDefaulted_GetRef();
		Exit.bExit = true;
		Exit.Actor = WorldHit.GetActor();
		Exit.Component = Component;
		Exit.Point = ExitPoint;
		Exit.Normal = ExitNormal;
		Exit.Surface = Surface;
		Exit.bThroughWall = true;

		Position = ExitPoint + Query.Direction * SurfaceEpsilon;
		Travelled = static_cast<float>(FVector::Dist(Query.Start, Position));
	}
	return Position;
}
