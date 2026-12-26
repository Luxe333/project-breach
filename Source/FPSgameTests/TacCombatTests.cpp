#include "Character/TacHitboxComponent.h"
#include "Core/TacContent.h"
#include "Data/TacHitboxSet.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "Equipment/TacThrownProjectile.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Components/BoxComponent.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "Weapons/TacBallistics.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	/** Throw-away game world with physics, destroyed at the end of the test. */
	struct FTestWorld
	{
		UWorld* World;

		FTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TacTestWorld"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());
			World->BeginPlay();
			// Without a game mode nobody starts play for the actors, and components would never register themselves.
			World->GetWorldSettings()->NotifyBeginPlay();
		}
		~FTestWorld()
		{
			World->EndPlay(EEndPlayReason::Quit);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** Solid box of one surface type. */
		AActor* AddWall(const FVector& Center, const FVector& HalfSize, EPhysicalSurface Surface)
		{
			AActor* Wall = World->SpawnActor<AActor>();
			UBoxComponent* Box = NewObject<UBoxComponent>(Wall);
			Box->InitBoxExtent(HalfSize);
			Box->SetCollisionProfileName(TEXT("BlockAll"));
			Box->SetCollisionObjectType(ECC_WorldStatic);
			UPhysicalMaterial* Material = NewObject<UPhysicalMaterial>(Wall);
			Material->SurfaceType = Surface;
			Box->SetPhysMaterialOverride(Material);
			Wall->SetRootComponent(Box);
			Box->SetWorldLocation(Center);
			Box->RegisterComponent();
			return Wall;
		}

		/** Body made of two capsules: a head above a chest, standing at Location. */
		UTacHitboxComponent* AddBody(const FVector& Location)
		{
			AActor* Body = World->SpawnActor<AActor>();
			USceneComponent* Root = NewObject<USceneComponent>(Body);
			Body->SetRootComponent(Root);
			Root->RegisterComponent();
			Body->SetActorLocation(Location);
			UTacHitboxComponent* Hitboxes = NewObject<UTacHitboxComponent>(Body);
			Hitboxes->RegisterComponent();
			return Hitboxes;
		}
	};

	/** Frame where every hitbox of the active set sits at Location: heads 60 cm up, everything else at the centre. */
	FTacHitboxFrame MakeFrame(double Time, const FVector& Location)
	{
		FTacHitboxFrame Frame;
		Frame.Time = Time;
		Frame.Center = Location;
		Frame.BoundingRadius = 120.f;
		for (const FTacHitboxDefinition& Box : UTacContent::Get().GetHitboxes().Hitboxes)
		{
			const float Height = Box.Region == ETacHitRegion::Head ? 60.f : 0.f;
			Frame.Points.Add(FVector3f(0.f, 0.f, Height));
			Frame.Points.Add(FVector3f(0.f, 0.f, Height + 4.f));
		}
		return Frame;
	}

	UTacFirearmDefinition* MakeGun(float Penetration)
	{
		UTacFirearmDefinition* Gun = NewObject<UTacFirearmDefinition>();
		Gun->Damage.BaseDamage = 40.f;
		Gun->Damage.FalloffStart = 100000.f;
		Gun->Damage.PenetrationDepth = Penetration;
		return Gun;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRayCapsuleTest, "FPSgame.Combat.RayCapsule", TestFlags)
bool FTacRayCapsuleTest::RunTest(const FString&)
{
	const FVector A(0., 0., 0.);
	const FVector B(0., 0., 100.);
	double Entry = 0.0, Exit = 0.0;

	TestTrue(TEXT("Hits the shaft"), UTacHitboxComponent::RayCapsule(FVector(-100., 0., 50.), FVector::ForwardVector, A, B, 10., Entry, Exit));
	TestEqual(TEXT("Entry distance"), Entry, 90.0, 0.001);
	TestEqual(TEXT("Exit distance"), Exit, 110.0, 0.001);
	TestFalse(TEXT("Misses beside the shaft"), UTacHitboxComponent::RayCapsule(FVector(-100., 10.5, 50.), FVector::ForwardVector, A, B, 10., Entry, Exit));
	TestTrue(TEXT("Hits the upper cap"), UTacHitboxComponent::RayCapsule(FVector(-100., 0., 108.), FVector::ForwardVector, A, B, 10., Entry, Exit));
	TestEqual(TEXT("Cap is round"), Entry, 94.0, 0.001);
	TestFalse(TEXT("Misses above the cap"), UTacHitboxComponent::RayCapsule(FVector(-100., 0., 111.), FVector::ForwardVector, A, B, 10., Entry, Exit));
	TestTrue(TEXT("Along the axis"), UTacHitboxComponent::RayCapsule(FVector(0., 0., 200.), FVector::DownVector, A, B, 10., Entry, Exit));
	TestEqual(TEXT("Axis entry"), Entry, 90.0, 0.001);
	TestFalse(TEXT("Behind the shooter"), UTacHitboxComponent::RayCapsule(FVector(100., 0., 50.), FVector::ForwardVector, A, B, 10., Entry, Exit));
	TestTrue(TEXT("Starting inside is an immediate hit"), UTacHitboxComponent::RayCapsule(FVector(0., 0., 50.), FVector::ForwardVector, A, B, 10., Entry, Exit) && Entry == 0.0);

	// Compare with a brute-force distance test on random rays.
	FRandomStream Random(42);
	for (int32 Index = 0; Index < 500; ++Index)
	{
		const FVector P = Random.GetUnitVector() * Random.FRandRange(0., 40.);
		const FVector Q = Random.GetUnitVector() * Random.FRandRange(0., 40.);
		const FVector Start = Random.GetUnitVector() * 200.0;
		const FVector Direction = (Random.GetUnitVector() * 30.0 - Start).GetSafeNormal();
		FVector OnRay, OnSegment;
		FMath::SegmentDistToSegmentSafe(Start, Start + Direction * 500.0, P, Q, OnRay, OnSegment);
		const double Distance = FVector::Dist(OnRay, OnSegment);
		if (FMath::Abs(Distance - 12.0) < 0.01)
		{
			continue;	// Grazing: rounding decides.
		}
		const bool bExpected = Distance < 12.0;
		const bool bHit = UTacHitboxComponent::RayCapsule(Start, Direction, P, Q, 12.0, Entry, Exit);
		if (bHit != bExpected)
		{
			AddError(FString::Printf(TEXT("Ray %d: distance %.3f, hit=%d"), Index, Distance, bHit));
		}
		else if (bHit && FMath::Abs(FMath::PointDistToSegment(Start + Direction * Entry, P, Q) - 12.0) > 0.01)
		{
			AddError(FString::Printf(TEXT("Ray %d: entry point is not on the surface"), Index));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacLagCompensationTest, "FPSgame.Combat.LagCompensation", TestFlags)
bool FTacLagCompensationTest::RunTest(const FString&)
{
	FTestWorld Test;
	UTacHitboxComponent* Body = Test.AddBody(FVector(1000., 0., 0.));

	// The target runs along Y at 5 m/s. Frames every 16 ms.
	for (int32 Index = 0; Index <= 12; ++Index)
	{
		const double Time = 100.0 + Index * 0.016;
		Body->PushFrame(MakeFrame(Time, FVector(1000., (Time - 100.0) * 500.0, 0.)));
	}
	const auto HitAt = [Body](double Time, double AimY, double AimZ, FTacHitboxHit& Hit)
	{
		const FVector Start(0., AimY, AimZ);
		return Body->Raycast(Time, Start, FVector::ForwardVector, 5000.f, Hit);
	};

	FTacHitboxHit Hit;
	TestTrue(TEXT("Aiming at the old position hits when rewound"), HitAt(100.0, 0., 0., Hit));
	TestFalse(TEXT("The same shot misses in the present"), HitAt(100.192, 0., 0., Hit));
	TestTrue(TEXT("Aiming at the present position hits in the present"), HitAt(100.192, 96., 0., Hit));
	TestTrue(TEXT("Frames are interpolated"), HitAt(100.104, 52., 0., Hit));
	TestTrue(TEXT("Head height hits the head"), HitAt(100.0, 0., 62., Hit) && Hit.Region == ETacHitRegion::Head);
	TestTrue(TEXT("Older than the history clamps to the oldest frame"), HitAt(50.0, 0., 0., Hit));
	TestTrue(TEXT("Newer than the history clamps to the newest frame"), HitAt(500.0, 96., 0., Hit));

	const UTacHitboxSubsystem* Subsystem = Test.World->GetSubsystem<UTacHitboxSubsystem>();
	TestTrue(TEXT("Living bodies stop bullets"), Subsystem->Raycast(100.0, FVector::ZeroVector, FVector::ForwardVector, 5000.f, {}, Hit));
	Body->SetHittable(false);
	TestFalse(TEXT("Dead bodies do not stop bullets"), Subsystem->Raycast(100.0, FVector::ZeroVector, FVector::ForwardVector, 5000.f, {}, Hit));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacPenetrationTest, "FPSgame.Combat.Penetration", TestFlags)
bool FTacPenetrationTest::RunTest(const FString&)
{
	const auto DamageBehind = [this](EPhysicalSurface Surface, double Thickness, float Penetration)
	{
		FTestWorld Test;
		Test.AddWall(FVector(500., 0., 0.), FVector(Thickness * 0.5, 300., 300.), Surface);
		UTacHitboxComponent* Body = Test.AddBody(FVector(1000., 0., 0.));
		Body->PushFrame(MakeFrame(0.0, FVector(1000., 0., 0.)));

		// Chaos publishes new physical materials to scene queries on the next physics step.
		Test.World->Tick(LEVELTICK_All, 0.016f);

		FTacBulletQuery Query;
		Query.World = Test.World;
		Query.Definition = MakeGun(Penetration);
		Query.RewindTime = 0.0;
		TArray<FTacBulletImpact> Impacts;
		TacBallistics::SolveBullet(Query, Impacts);
		for (const FTacBulletImpact& Impact : Impacts)
		{
			if (Impact.bCharacter)
			{
				TestTrue(TEXT("Hits behind a wall are flagged"), Impact.bThroughWall);
				return Impact.Damage;
			}
		}
		return 0.f;
	};

	const float ThinWood = DamageBehind(TacSurface::Wood, 5.0, 25.f);
	const float ThickWood = DamageBehind(TacSurface::Wood, 30.0, 25.f);
	const float Concrete = DamageBehind(TacSurface::Concrete, 15.0, 25.f);
	TestTrue(TEXT("Thin wood barely slows a rifle round"), ThinWood > 28.f && ThinWood < 40.f);
	TestTrue(TEXT("Thicker cover costs more damage"), ThickWood > 0.f && ThickWood < ThinWood);
	TestTrue(TEXT("Concrete costs more than wood"), Concrete > 0.f && Concrete < ThinWood);
	TestEqual(TEXT("A wall thicker than the power stops the bullet"), DamageBehind(TacSurface::Concrete, 40.0, 25.f), 0.f);
	TestEqual(TEXT("Solid metal stops everything"), DamageBehind(TacSurface::SolidMetal, 1.0, 100.f), 0.f);
	TestEqual(TEXT("Weak rounds do not penetrate"), DamageBehind(TacSurface::Wood, 30.0, 5.f), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacFlashTest, "FPSgame.Utility.FlashExposure", TestFlags)
bool FTacFlashTest::RunTest(const FString&)
{
	const FVector Eye = FVector::ZeroVector;
	const FVector Look = FVector::ForwardVector;
	const auto Blindness = [&](const FVector& Flash) { return ATacFlashProjectile::ComputeBlindness(Eye, Look, Flash, 2000.f); };

	TestTrue(TEXT("Looking straight at it blinds"), Blindness(FVector(400., 0., 0.)) > 0.9f);
	TestTrue(TEXT("Turning away helps"), Blindness(FVector(-400., 0., 0.)) < 0.2f);
	TestTrue(TEXT("Side view is in between"), Blindness(FVector(0., 400., 0.)) < Blindness(FVector(400., 0., 0.)) && Blindness(FVector(0., 400., 0.)) > Blindness(FVector(-400., 0., 0.)));
	TestTrue(TEXT("Distance helps"), Blindness(FVector(1600., 0., 0.)) < Blindness(FVector(400., 0., 0.)));
	TestEqual(TEXT("Out of range does nothing"), Blindness(FVector(2100., 0., 0.)), 0.f);
	return true;
}

#endif
