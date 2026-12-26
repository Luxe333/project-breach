#include "Match/TacTravel.h"
#include "Misc/AutomationTest.h"
#include "Online/TacOnlineServices.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRatingTest, "FPSgame.Online.Rating", TestFlags)
bool FTacRatingTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Equal opponents"), TacRating::GetExpectedScore(1200.f, 1200.f), 0.5f, 0.001f);
	TestEqual(TEXT("Chances add up to one"), TacRating::GetExpectedScore(1350.f, 1100.f) + TacRating::GetExpectedScore(1100.f, 1350.f), 1.f, 0.001f);
	TestTrue(TEXT("The stronger player is the favourite"), TacRating::GetExpectedScore(1500.f, 1200.f) > 0.75f);

	const float Win = TacRating::Update(1200.f, 1200.f, 1.f);
	const float Loss = TacRating::Update(1200.f, 1200.f, 0.f);
	TestTrue(TEXT("A win gains, a loss costs"), Win > 1200.f && Loss < 1200.f);
	TestEqual(TEXT("Between equals both are worth the same"), Win - 1200.f, 1200.f - Loss, 0.01f);
	TestEqual(TEXT("A draw between equals changes nothing"), TacRating::Update(1200.f, 1200.f, 0.5f), 1200.f, 0.01f);
	TestTrue(TEXT("Beating a stronger opponent is worth more"), TacRating::Update(1200.f, 1500.f, 1.f) - 1200.f > Win - 1200.f);

	float LastFloor = -1.f;
	FString LastName;
	int32 Ranks = 0;
	for (float Rating = 0.f; Rating <= 4000.f; Rating += 5.f)
	{
		const TacRating::FRank Rank = TacRating::GetRank(Rating);
		if (Rank.Name.ToString() != LastName)
		{
			TestTrue(TEXT("Ranks rise with the rating"), Rank.Floor > LastFloor || Ranks == 0);
			LastFloor = Rank.Floor;
			LastName = Rank.Name.ToString();
			++Ranks;
		}
		TestTrue(TEXT("A rating lies within its rank"), Rating >= Rank.Floor && (Rank.Ceiling <= Rank.Floor || Rating < Rank.Ceiling));
	}
	TestTrue(TEXT("There are several ranks"), Ranks >= 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacTravelTest, "FPSgame.Online.TravelOptions", TestFlags)
bool FTacTravelTest::RunTest(const FString& Parameters)
{
	FTacMatchSetup Setup;
	Setup.Rules = TEXT("DA_Rules_Casual");
	Setup.BotsPerTeam = 3;
	Setup.BotSkill = 2;
	TestEqual(TEXT("Offline match"), Setup.ToOptions(), FString(TEXT("Bots=3?BotSkill=2?Rules=DA_Rules_Casual")));

	Setup.Password = TEXT("secret");
	TestFalse(TEXT("An offline match needs no password"), Setup.ToOptions().Contains(TEXT("Password")));
	Setup.bHost = true;
	Setup.bRecord = true;
	TestEqual(TEXT("Recorded lobby"), Setup.ToOptions(), FString(TEXT("listen?Bots=3?BotSkill=2?Rules=DA_Rules_Casual?Password=secret?Record=1")));

	// Whatever is typed into a text field stays the value of one option.
	Setup.Password = TEXT(" a?Bots=0 TimeScale=9#x ");
	const FString Options = Setup.ToOptions();
	TestTrue(TEXT("No option can be smuggled in"), Options.Contains(TEXT("Password=aBots0TimeScale9x?")));
	TestFalse(TEXT("The original value is gone"), Options.Contains(TEXT("TimeScale=9")));
	TestEqual(TEXT("Addresses stay intact"), TacTravel::Sanitize(TEXT("server-1.example.org:7777")), FString(TEXT("server-1.example.org:7777")));

	Setup.BotSkill = 99;
	Setup.BotsPerTeam = -4;
	TestTrue(TEXT("Numbers are clamped"), Setup.ToOptions().Contains(TEXT("Bots=0?BotSkill=2")));
	return true;
}

#endif
