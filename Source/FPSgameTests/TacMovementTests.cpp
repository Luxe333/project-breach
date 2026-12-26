#include "Misc/AutomationTest.h"
#include "Movement/TacCharacterMovement.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float Run = 560.f;
	constexpr float Wish = 60.f;
	constexpr float Rate = 12.f * Run;
	constexpr float Cap = Run * 1.45f;
	constexpr float Step = 1.f / 64.f;

	/** One jump of 0.7 s, strafing towards a turn of TurnRate degrees per second. Returns the speed at landing. */
	FVector Hop(FVector Velocity, float& Yaw, float TurnRate, float Side, bool bStrafe)
	{
		for (float Time = 0.f; Time < 0.7f; Time += Step)
		{
			Yaw += Side * TurnRate * Step;
			const float Direction = FMath::DegreesToRadians(Yaw + (bStrafe ? Side * 90.f : 0.f));
			Velocity = UTacCharacterMovement::AirStrafe(Velocity, FVector(FMath::Cos(Direction), FMath::Sin(Direction), 0.f), Wish, Rate, Cap, Step);
		}
		return Velocity;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacAirStrafeTest, "FPSgame.Movement.AirStrafe", TestFlags)
bool FTacAirStrafeTest::RunTest(const FString& Parameters)
{
	float Yaw = 0.f;
	const FVector Start(Run, 0.f, 0.f);
	TestEqual(TEXT("Holding forward adds nothing"), Hop(Start, Yaw, 0.f, 1.f, false).Size2D(), static_cast<double>(Run), 1.0);

	Yaw = 0.f;
	const double Straight = Hop(Start, Yaw, 0.f, 1.f, true).Size2D();
	TestTrue(TEXT("Strafing without turning adds next to nothing"), Straight < Run * 1.02);

	Yaw = 0.f;
	FVector Velocity = Start;
	double Previous = Run;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Velocity = Hop(Velocity, Yaw, 120.f, Index % 2 ? -1.f : 1.f, true);
		TestTrue(TEXT("Strafing through a turn gains speed with every hop"), Velocity.Size2D() > Previous + 20.0);
		Previous = Velocity.Size2D();
	}
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Velocity = Hop(Velocity, Yaw, 400.f, Index % 2 ? -1.f : 1.f, true);
	}
	TestTrue(TEXT("Speed never passes the ceiling"), Velocity.Size2D() <= Cap + 0.5);

	// Faster than the ceiling already (an explosion, a slide): the input cannot add more, and nothing is taken away.
	const FVector Fast(Cap * 1.3f, 0.f, 0.f);
	const FVector Pushed = UTacCharacterMovement::AirStrafe(Fast, FVector(0.f, 1.f, 0.f), Wish, Rate, Cap, Step);
	TestTrue(TEXT("Existing speed is kept"), FMath::IsNearlyEqual(Pushed.Size2D(), Fast.Size2D(), 0.5));

	// Vertical speed is not touched.
	const FVector Falling(300.f, 0.f, -500.f);
	TestEqual(TEXT("Falling speed unchanged"), UTacCharacterMovement::AirStrafe(Falling, FVector(0.f, 1.f, 0.f), Wish, Rate, Cap, Step).Z, -500.0);
	return true;
}

#endif
