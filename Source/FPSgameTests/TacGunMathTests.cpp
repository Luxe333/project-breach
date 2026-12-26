#include "Misc/AutomationTest.h"
#include "Weapons/TacGunMath.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
	constexpr float Interval = 0.1f;

	FTacRecoilProfile MakeRecoil()
	{
		FTacRecoilProfile Recoil;
		Recoil.Pattern = { { 0., 0. }, { 0.1, 0.8 }, { 0.2, 1.8 }, { -0.3, 2.9 }, { -0.9, 3.6 }, { -0.2, 4.0 }, { 0.7, 4.2 }, { 1.2, 4.1 } };
		Recoil.LoopStart = 4;
		Recoil.PatternJitter = 0.05f;
		return Recoil;
	}

	/** Fires a spray and returns the aim offset each round left with. */
	TArray<FVector2f> FireSpray(const FTacRecoilProfile& Recoil, const FTacAccuracyProfile& Accuracy, int32 Shots, float Spacing, uint32 Salt, FTacSprayState& State)
	{
		TArray<FVector2f> Offsets;
		for (int32 Shot = 0; Shot < Shots; ++Shot)
		{
			const FTacTicks Now = TacClock::FromSeconds(10.0 + Shot * Spacing);
			const FTacSprayState Recovered = TacGunMath::Recover(State, Recoil, Accuracy, Interval, Now);
			Offsets.Add(Recovered.Offset);
			State = TacGunMath::ApplyShot(Recovered, Recoil, Accuracy, FTacShooterStance(), Now, TacGunMath::MakeShotSeed(Salt, static_cast<uint16>(Shot)));
		}
		return Offsets;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRecoilDeterminismTest, "FPSgame.Weapons.Recoil.Determinism", TestFlags)
bool FTacRecoilDeterminismTest::RunTest(const FString&)
{
	const FTacRecoilProfile Recoil = MakeRecoil();
	const FTacAccuracyProfile Accuracy;

	// Two machines, same inputs: identical to the last bit, or prediction falls apart.
	FTacSprayState ClientState, ServerState;
	const TArray<FVector2f> Client = FireSpray(Recoil, Accuracy, 40, Interval, 1234, ClientState);
	const TArray<FVector2f> Server = FireSpray(Recoil, Accuracy, 40, Interval, 1234, ServerState);
	TestTrue(TEXT("Client and server compute identical sprays"), Client == Server);

	// The first bullet goes exactly where the crosshair is.
	TestTrue(TEXT("First shot has no recoil offset"), Client[0].IsNearlyZero());

	// The pattern, not chance, dominates: two sprays with different seeds stay close together.
	FTacSprayState OtherState;
	const TArray<FVector2f> Other = FireSpray(Recoil, Accuracy, 8, Interval, 98765, OtherState);
	for (int32 Shot = 0; Shot < Other.Num(); ++Shot)
	{
		TestTrue(FString::Printf(TEXT("Shot %d is learnable"), Shot), FVector2f::Distance(Client[Shot], Other[Shot]) < 0.35f);
	}

	// Without jitter it follows the authored pattern to the digit.
	FTacRecoilProfile Exact = Recoil;
	Exact.PatternJitter = 0.f;
	FTacSprayState ExactState;
	const TArray<FVector2f> ExactOffsets = FireSpray(Exact, Accuracy, 8, Interval, 1, ExactState);
	for (int32 Shot = 0; Shot < 8; ++Shot)
	{
		TestTrue(FString::Printf(TEXT("Shot %d matches the pattern"), Shot), ExactOffsets[Shot].Equals(FVector2f(Exact.Pattern[Shot]), 0.001f));
	}

	// Long sprays loop instead of climbing without limit.
	TestTrue(TEXT("Spray stays bounded"), Client.Last().Size() < 12.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRecoilRecoveryTest, "FPSgame.Weapons.Recoil.Recovery", TestFlags)
bool FTacRecoilRecoveryTest::RunTest(const FString&)
{
	const FTacRecoilProfile Recoil = MakeRecoil();
	const FTacAccuracyProfile Accuracy;
	FTacSprayState State;
	FireSpray(Recoil, Accuracy, 6, Interval, 7, State);
	const double LastShot = 10.0 + 5 * Interval;

	const auto At = [&](double Seconds) { return TacGunMath::Recover(State, Recoil, Accuracy, Interval, TacClock::FromSeconds(LastShot + Seconds)); };
	TestEqual(TEXT("No recovery inside the shot interval"), At(Interval).SprayIndex, State.SprayIndex);
	TestTrue(TEXT("Aim comes back over time"), At(0.3).Offset.Size() < At(0.15).Offset.Size());
	TestFalse(TEXT("Fully recovered state counts as a first shot"), At(2.0).bFired);

	// Recovery is a function of elapsed time only. Asking often must not change the answer.
	FTacSprayState Polled = State;
	for (int32 Frame = 0; Frame < 30; ++Frame)
	{
		(void)TacGunMath::Recover(State, Recoil, Accuracy, Interval, TacClock::FromSeconds(LastShot + Frame * 0.01));
	}
	TestTrue(TEXT("Evaluating recovery has no side effects"), Polled.Offset == State.Offset && Polled.SprayIndex == State.SprayIndex);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacAccuracyTest, "FPSgame.Weapons.Accuracy.Stances", TestFlags)
bool FTacAccuracyTest::RunTest(const FString&)
{
	const FTacAccuracyProfile Accuracy;
	FTacSprayState Firing;
	Firing.bFired = true;

	const auto Spread = [&](float Speed, bool bCrouched, bool bAirborne)
	{
		FTacShooterStance Stance;
		Stance.SpeedFraction = Speed;
		Stance.bCrouched = bCrouched;
		Stance.bAirborne = bAirborne;
		return TacGunMath::ComputeSpread(Firing, Accuracy, Stance, false);
	};

	const float Crouching = Spread(0.f, true, false);
	const float Standing = Spread(0.f, false, false);
	const float Walking = Spread(0.5f, false, false);
	const float Running = Spread(1.f, false, false);
	const float Jumping = Spread(1.f, false, true);
	TestTrue(TEXT("Crouching beats standing"), Crouching < Standing);
	TestTrue(TEXT("Standing beats walking"), Standing < Walking);
	TestTrue(TEXT("Walking beats running"), Walking < Running);
	TestTrue(TEXT("Running beats jumping"), Running < Jumping);
	TestEqual(TEXT("Creeping below the steady threshold is free"), Spread(Accuracy.SteadySpeedFraction, false, false), Standing);
	TestTrue(TEXT("Crouching in the air gives no bonus"), Spread(1.f, true, true) >= Jumping);

	const FTacShooterStance Still;
	TestTrue(TEXT("First shot is the most accurate"), TacGunMath::ComputeSpread(FTacSprayState(), Accuracy, Still, false) < Standing);

	// Every sample stays inside the cone and the cone is used evenly.
	const FRotator Aim(12.0, 77.0, 0.0);
	FVector Mean = FVector::ZeroVector;
	for (uint32 Seed = 0; Seed < 4000; ++Seed)
	{
		const FVector Direction = TacGunMath::ComputeShotDirection(Aim, FVector2f::ZeroVector, 3.f, TacGunMath::MakeShotSeed(Seed, 1));
		const double Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Direction | Aim.Vector(), -1.0, 1.0)));
		if (Angle > 3.01)
		{
			AddError(FString::Printf(TEXT("Shot left the cone: %.3f degrees"), Angle));
			break;
		}
		Mean += Direction;
	}
	TestTrue(TEXT("Spread has no bias"), FMath::RadiansToDegrees(FMath::Acos(Mean.GetSafeNormal() | Aim.Vector())) < 0.12);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacArmorTest, "FPSgame.Weapons.Damage.ArmorAndRange", TestFlags)
bool FTacArmorTest::RunTest(const FString&)
{
	const TacGunMath::FArmorResult Bare = TacGunMath::ResolveArmor(40.f, 0.5f, 0.f);
	TestEqual(TEXT("No armour: full damage"), Bare.HealthDamage, 40.f);

	const TacGunMath::FArmorResult Worn = TacGunMath::ResolveArmor(40.f, 0.75f, 100.f);
	TestEqual(TEXT("Armour absorbs the non-penetrating share"), Worn.HealthDamage, 30.f);
	TestEqual(TEXT("Armour wears at half the absorbed damage"), Worn.ArmorDamage, 5.f);

	const TacGunMath::FArmorResult Breaking = TacGunMath::ResolveArmor(100.f, 0.f, 10.f);
	TestEqual(TEXT("Breaking vest is used up"), Breaking.ArmorDamage, 10.f);
	TestEqual(TEXT("Breaking vest absorbs only what it has left"), Breaking.HealthDamage, 80.f);

	TestFalse(TEXT("Legs are never armoured"), TacGunMath::IsRegionArmored(ETacHitRegion::Leg, true, true));
	TestFalse(TEXT("A vest does not protect the head"), TacGunMath::IsRegionArmored(ETacHitRegion::Head, true, false));
	TestTrue(TEXT("A helmet does"), TacGunMath::IsRegionArmored(ETacHitRegion::Head, true, true));

	FTacDamageProfile Damage;
	Damage.FalloffStart = 1000.f;
	Damage.RangeRetention = 0.9f;
	TestEqual(TEXT("No falloff at close range"), TacGunMath::GetRangeFactor(Damage, 900.f), 1.f);
	TestEqual(TEXT("One step per ten metres"), TacGunMath::GetRangeFactor(Damage, 2000.f), 0.9f, 0.0001f);
	TestEqual(TEXT("Steps multiply"), TacGunMath::GetRangeFactor(Damage, 3000.f), 0.81f, 0.0001f);
	return true;
}

#endif
