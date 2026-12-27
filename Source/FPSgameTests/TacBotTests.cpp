#include "AI/TacTeamMemory.h"
#include "Data/TacMatchRules.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacTeamMemoryTest, "FPSgame.Bots.TeamMemory", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FTacTeamMemoryTest::RunTest(const FString&)
{
	// Any object can stand in for an opponent.
	const UObject* First = NewObject<UTacMatchRules>();
	const UObject* Second = NewObject<UTacMatchRules>();
	const FVector Site(1000., 0., 0.);
	constexpr double Radius = 2500.0;

	FTacTeamMemory Memory;
	TestEqual(TEXT("Nobody is known at first"), Memory.CountNear(Site, Radius, 0.0), 0);

	TestTrue(TEXT("The first sighting is news"), Memory.Note(First, Site, 10.0));
	TestFalse(TEXT("Keeping somebody in view is not"), Memory.Note(First, Site, 10.1));
	TestEqual(TEXT("The same opponent counts once"), Memory.CountNear(Site, Radius, 10.1), 1);

	TestTrue(TEXT("A second opponent is news"), Memory.Note(Second, Site + FVector(500., 0., 0.), 11.0));
	TestEqual(TEXT("Both are known"), Memory.CountNear(Site, Radius, 11.0), 2);
	TestEqual(TEXT("But not at a place far away"), Memory.CountNear(Site + FVector(9000., 0., 0.), Radius, 11.0), 0);

	Memory.Note(Second, Site + FVector(9000., 0., 0.), 12.0);
	TestEqual(TEXT("The last seen position counts"), Memory.CountNear(Site, Radius, 12.0), 1);

	TestEqual(TEXT("Sightings go out of date"), Memory.CountNear(Site, Radius, 10.1 + FTacTeamMemory::Duration + 0.1), 0);
	TestTrue(TEXT("Seeing somebody again after that is news"), Memory.Note(First, Site, 10.1 + FTacTeamMemory::Duration + 0.1));

	Memory.Forget(First);
	TestEqual(TEXT("The dead are forgotten"), Memory.CountNear(Site, Radius, 15.2), 0);
	Memory.Note(First, Site, 16.0);
	Memory.Reset();
	TestEqual(TEXT("A new round starts from nothing"), Memory.CountNear(Site, Radius, 16.0), 0);
	return true;
}

#endif
