#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Cosmetics/TacLocker.h"
#include "Data/TacAnimationSet.h"
#include "Data/TacItemDefinition.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Weapons/TacMelee.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;

	const UTacCaseDefinition* FirstCase()
	{
		const UTacCosmeticsCatalog& Catalog = UTacContent::Get().GetCosmetics();
		return Catalog.Cases.Num() > 0 ? Catalog.Cases[0].Get() : nullptr;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacRoundCoinsTest, "FPSgame.Cosmetics.RoundCoins", TestFlags)
bool FTacRoundCoinsTest::RunTest(const FString&)
{
	// The rule asked for: 5 to 15 coins per round, depending on eliminations.
	const UTacCosmeticsCatalog* Defaults = GetDefault<UTacCosmeticsCatalog>();
	TestEqual(TEXT("No elimination"), Defaults->ComputeRoundCoins(0), 5);
	TestEqual(TEXT("One elimination"), Defaults->ComputeRoundCoins(1), 7);
	TestEqual(TEXT("Three eliminations"), Defaults->ComputeRoundCoins(3), 11);
	TestEqual(TEXT("A whole team"), Defaults->ComputeRoundCoins(5), 15);
	TestEqual(TEXT("Never more than the ceiling"), Defaults->ComputeRoundCoins(9), 15);
	TestEqual(TEXT("Never less than the floor"), Defaults->ComputeRoundCoins(-2), 5);

	const UTacCosmeticsCatalog& Content = UTacContent::Get().GetCosmetics();
	for (int32 Kills = 0; Kills <= 10; ++Kills)
	{
		const int32 Coins = Content.ComputeRoundCoins(Kills);
		TestTrue(FString::Printf(TEXT("Content rules stay within 5..15 for %d eliminations"), Kills), Coins >= 5 && Coins <= 15);
	}
	TestEqual(TEXT("Content rules match the request at five eliminations"), Content.ComputeRoundCoins(5), 15);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacCaseOddsTest, "FPSgame.Cosmetics.CaseOdds", TestFlags)
bool FTacCaseOddsTest::RunTest(const FString&)
{
	const UTacCosmeticsCatalog& Catalog = UTacContent::Get().GetCosmetics();
	TestTrue(TEXT("There are cases"), Catalog.Cases.Num() > 0);
	for (const UTacCaseDefinition* Case : Catalog.Cases)
	{
		if (!TestNotNull(TEXT("Case"), Case))
		{
			continue;
		}
		TestEqual(*FString::Printf(TEXT("%s costs 50 coins"), *Case->GetName()), Case->Price, 50);
		const TArray<float> Odds = Case->GetOdds();
		float Sum = 0.f;
		for (const float Chance : Odds)
		{
			Sum += Chance;
		}
		TestEqual(*FString::Printf(TEXT("%s odds add up to one"), *Case->GetName()), Sum, 1.f, 1e-4f);

		// Draw many times with a fixed seed: every tier turns up as often as the printed odds say.
		constexpr int32 Draws = 40000;
		TArray<int32> Counts;
		Counts.SetNumZeroed(Odds.Num());
		FRandomStream Random(1234);
		for (int32 Draw = 0; Draw < Draws; ++Draw)
		{
			const UTacSkinDefinition* Skin = Case->Roll(Random);
			if (!Skin || !Case->Skins.Contains(Skin))
			{
				AddError(TEXT("A roll returned a finish that is not in the case"));
				return false;
			}
			++Counts[static_cast<int32>(Skin->Rarity)];
		}
		for (int32 Tier = 0; Tier < Odds.Num(); ++Tier)
		{
			const double Expected = Odds[Tier];
			const double Seen = static_cast<double>(Counts[Tier]) / Draws;
			const double Allowed = FMath::Max(4.0 * FMath::Sqrt(Expected * (1.0 - Expected) / Draws), 0.002);
			TestTrue(*FString::Printf(TEXT("%s tier %d: %.4f drawn, %.4f printed"), *Case->GetName(), Tier, Seen, Expected), FMath::Abs(Seen - Expected) <= Allowed);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacLockerTest, "FPSgame.Cosmetics.Locker", TestFlags)
bool FTacLockerTest::RunTest(const FString&)
{
	const UTacCaseDefinition* Case = FirstCase();
	const UTacCosmeticsCatalog& Catalog = UTacContent::Get().GetCosmetics();
	if (!TestNotNull(TEXT("A case to open"), Case))
	{
		return false;
	}
	const FString Path = FPaths::ProjectIntermediateDir() / TEXT("Tests") / TEXT("LockerTest.json");
	IFileManager::Get().Delete(*Path);

	FTacLocker Locker(Path);
	Locker.Load();
	TestEqual(TEXT("A new locker is empty"), Locker.GetCoins(), 0);

	FRandomStream Random(7);
	FTacOwnedSkin Item;
	Locker.AddCoins(30, true);
	TestTrue(TEXT("Not enough coins"), Locker.OpenCase(*Case, Random, Item) == ETacUnboxResult::NotEnoughCoins);
	TestEqual(TEXT("A refused opening costs nothing"), Locker.GetCoins(), 30);
	Locker.AddCoins(-100, true);
	TestEqual(TEXT("Negative awards are ignored"), Locker.GetCoins(), 30);

	Locker.AddCoins(25, true);
	TestTrue(TEXT("Opening succeeds"), Locker.OpenCase(*Case, Random, Item) == ETacUnboxResult::Success);
	TestEqual(TEXT("A case costs 50"), Locker.GetCoins(), 5);
	TestEqual(TEXT("The finish is in the locker"), Locker.CountOwned(Item.Skin), 1);
	TestEqual(TEXT("Counted"), Locker.GetData().CasesOpened, 1);
	TestEqual(TEXT("Rounds counted"), Locker.GetData().RoundsRewarded, 2);

	const UTacSkinDefinition* Skin = Catalog.FindSkin(Item.Skin);
	if (!TestNotNull(TEXT("The finish exists"), Skin))
	{
		return false;
	}
	TestTrue(TEXT("Owned finishes can be equipped"), Locker.Equip(*Skin));
	TestTrue(TEXT("Equipped on its weapon"), Locker.GetEquipped(*Skin->Weapon) == Skin->GetFName());
	const TArray<FTacSkinChoice> Choices = Locker.BuildChoices(Catalog, UTacContent::Get().GetCatalog());
	TestEqual(TEXT("One choice for the server"), Choices.Num(), 1);
	if (Choices.Num() == 1)
	{
		TestTrue(TEXT("The choice names the finish"), Catalog.GetSkin(Choices[0].Skin) == Skin);
	}
	const UTacSkinDefinition* Unowned = Catalog.Skins.FindByPredicate([Skin](const UTacSkinDefinition* Other) { return Other && Other != Skin; })->Get();
	TestFalse(TEXT("Finishes not owned cannot be equipped"), Locker.Equip(*Unowned));

	TestTrue(TEXT("Saved"), Locker.Save());
	FTacLocker Reloaded(Path);
	Reloaded.Load();
	TestEqual(TEXT("Coins survive a restart"), Reloaded.GetCoins(), 5);
	TestEqual(TEXT("Finishes survive a restart"), Reloaded.CountOwned(Item.Skin), 1);
	TestTrue(TEXT("The choice survives a restart"), Reloaded.GetEquipped(*Skin->Weapon) == Skin->GetFName());

	const int32 Value = Reloaded.Scrap(Item.Id, Catalog);
	TestEqual(TEXT("Scrapping pays by rarity"), Value, Catalog.GetScrapValue(Skin->Rarity));
	TestEqual(TEXT("Scrapped coins are added"), Reloaded.GetCoins(), 5 + Value);
	TestEqual(TEXT("The finish is gone"), Reloaded.CountOwned(Item.Skin), 0);
	TestTrue(TEXT("The last copy takes the finish off the weapon"), Reloaded.GetEquipped(*Skin->Weapon).IsNone());
	TestEqual(TEXT("Unknown items pay nothing"), Reloaded.Scrap(FGuid::NewGuid(), Catalog), 0);

	// Expected value of a case must stay well below its price, or scrapping would print coins.
	for (const UTacCaseDefinition* Each : Catalog.Cases)
	{
		const TArray<float> Odds = Each->GetOdds();
		float Expected = 0.f;
		for (int32 Tier = 0; Tier < Odds.Num(); ++Tier)
		{
			Expected += Odds[Tier] * Catalog.GetScrapValue(static_cast<ETacRarity>(Tier));
		}
		TestTrue(*FString::Printf(TEXT("%s scraps for %.1f on average, less than its price"), *Each->GetName(), Expected), Expected < Each->Price * 0.5f);
	}

	// A damaged file must not break anything.
	FFileHelper::SaveStringToFile(TEXT("{ not json"), *Path);
	FTacLocker Broken(Path);
	Broken.Load();
	TestEqual(TEXT("An unreadable file starts empty"), Broken.GetCoins(), 0);
	IFileManager::Get().Delete(*Path);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacCosmeticContentTest, "FPSgame.Cosmetics.Content", TestFlags)
bool FTacCosmeticContentTest::RunTest(const FString&)
{
	const UTacCosmeticsCatalog& Catalog = UTacContent::Get().GetCosmetics();
	const UTacItemCatalog& Items = UTacContent::Get().GetCatalog();
	TestTrue(TEXT("Finishes exist"), Catalog.Skins.Num() >= 20);
	TSet<FName> Names;
	for (const UTacSkinDefinition* Skin : Catalog.Skins)
	{
		if (!TestNotNull(TEXT("Finish"), Skin))
		{
			continue;
		}
		const FString Name = Skin->GetName();
		TestTrue(*(Name + TEXT(" fits a weapon in the item catalog")), Skin->Weapon && Items.IndexOf(Skin->Weapon) != UTacItemCatalog::InvalidIndex);
		TestTrue(*(Name + TEXT(" replaces the body material")), Skin->Materials.Num() > 0 && Skin->Materials[0] != nullptr);
		TestNotNull(*(Name + TEXT(" has a menu swatch")), Skin->Swatch.Get());
		TestFalse(*(Name + TEXT(" has a name")), Skin->DisplayName.IsEmpty());
		TestFalse(*(Name + TEXT(" is unique")), Names.Contains(Skin->GetFName()));
		Names.Add(Skin->GetFName());
		bool bInCase = false;
		for (const UTacCaseDefinition* Case : Catalog.Cases)
		{
			bInCase |= Case && Case->Skins.Contains(Skin);
		}
		TestTrue(*(Name + TEXT(" can be found in a case")), bInCase);
	}
	for (const UTacCaseDefinition* Case : Catalog.Cases)
	{
		for (int32 Tier = 0; Tier < static_cast<int32>(ETacRarity::Count); ++Tier)
		{
			TestTrue(*FString::Printf(TEXT("%s holds a finish of tier %d"), *Case->GetName(), Tier),
				Case->Skins.ContainsByPredicate([Tier](const UTacSkinDefinition* Skin) { return Skin && static_cast<int32>(Skin->Rarity) == Tier; }));
		}
	}
	const UTacMeleeDefinition* Knife = Items.StartingMelee;
	if (TestNotNull(TEXT("Everybody gets a knife"), Knife))
	{
		TestTrue(TEXT("Knife slot"), Knife->Slot == ETacEquipSlot::Melee);
		TestEqual(TEXT("The knife is not for sale"), Knife->Price, 0);
		TestTrue(TEXT("The knife is in the network catalog"), Items.IndexOf(Knife) != UTacItemCatalog::InvalidIndex);
		TestTrue(TEXT("Knife has an animation set"), Knife->Animations != nullptr);
		TestTrue(TEXT("Knife has a mesh"), Knife->Presentation.BodyMesh != nullptr);
		TestTrue(TEXT("Knife finishes exist"), Catalog.Skins.ContainsByPredicate([Knife](const UTacSkinDefinition* Skin) { return Skin && Skin->Weapon == Knife; }));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacKnifeRulesTest, "FPSgame.Combat.KnifeRules", TestFlags)
bool FTacKnifeRulesTest::RunTest(const FString&)
{
	const FVector Victim(0.f, 0.f, 0.f);
	const FVector Facing(1.f, 0.f, 0.f);
	TestTrue(TEXT("Straight behind"), ATacMelee::IsFromBehind(FVector(-100.f, 0.f, 0.f), Victim, Facing, 65.f));
	TestTrue(TEXT("Behind and a little to the side"), ATacMelee::IsFromBehind(FVector(-100.f, 60.f, 0.f), Victim, Facing, 65.f));
	TestFalse(TEXT("From the flank"), ATacMelee::IsFromBehind(FVector(0.f, 100.f, 0.f), Victim, Facing, 65.f));
	TestFalse(TEXT("From the front"), ATacMelee::IsFromBehind(FVector(100.f, 0.f, 0.f), Victim, Facing, 65.f));
	TestTrue(TEXT("Height does not matter"), ATacMelee::IsFromBehind(FVector(-100.f, 0.f, 80.f), Victim, Facing, 65.f));
	TestFalse(TEXT("Standing inside the target decides nothing"), ATacMelee::IsFromBehind(Victim, Victim, Facing, 65.f));

	// Damage values: two slashes never kill from the front, one thrust from behind always does, even through a vest.
	const UTacMeleeDefinition* Knife = UTacContent::Get().GetCatalog().StartingMelee;
	if (TestNotNull(TEXT("Knife"), Knife))
	{
		TestTrue(TEXT("Two front slashes leave the target standing"), Knife->Slash.Damage * 2.f < 100.f);
		// A vest absorbs what penetration does not carry through (TacGunMath::ResolveArmor).
		TestTrue(TEXT("A thrust from behind kills through armour"), Knife->Thrust.BackDamage * Knife->ArmorPenetration >= 100.f);
		TestTrue(TEXT("A slash from behind does not kill a full-health target"), Knife->Slash.BackDamage < 100.f);
		TestTrue(TEXT("Slashes are quicker than thrusts"), Knife->Slash.Interval < Knife->Thrust.Interval && Knife->Slash.WindUp < Knife->Thrust.WindUp);
		TestTrue(TEXT("Within arm's reach"), Knife->Slash.Range > 100.f && Knife->Slash.Range < 220.f);
	}
	return true;
}

#endif
