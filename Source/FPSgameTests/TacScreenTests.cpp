#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Settings/TacUserSettings.h"
#include "Style/TacInterfaceSet.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/TacWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacInterfaceAssetTest, "FPSgame.Content.Interface", TestFlags)
bool FTacInterfaceAssetTest::RunTest(const FString& Parameters)
{
	const UTacInterfaceSet& Interface = UTacInterface::Get();
	const UEnum& Glyphs = *StaticEnum<ETacGlyph>();
	for (int32 Index = 0; Index < Glyphs.NumEnums() - 1; ++Index)
	{
		const ETacGlyph Glyph = static_cast<ETacGlyph>(Glyphs.GetValueByIndex(Index));
		if (Glyph != ETacGlyph::None)
		{
			TestNotNull(TEXT("Glyph ") + Glyphs.GetNameStringByIndex(Index), Interface.FindGlyph(Glyph));
		}
	}
	return true;
}

/**
 * Builds every widget class of the game without a match, a player or a game state around it. That is exactly the
 * situation in the first frames after joining a server, and the place where interface code likes to crash.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacScreenTest, "FPSgame.Interface.Screens", TestFlags)
bool FTacScreenTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("TacScreenTestWorld"));
	FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
	Context.SetCurrentWorld(World);

	int32 Built = 0;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		UClass* Class = *It;
		if (!Class->IsChildOf(UTacWidget::StaticClass()) || Class->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
		{
			continue;
		}
		UUserWidget* Widget = CreateWidget<UUserWidget>(World, Class);
		if (TestNotNull(Class->GetName(), Widget))
		{
			const TSharedRef<SWidget> Slate = Widget->TakeWidget();
			Slate->SlatePrepass(1.f);
			++Built;
		}
	}
	TestTrue(FString::Printf(TEXT("%d widget classes were built"), Built), Built >= 20);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTacUserSettingsTest, "FPSgame.Interface.UserSettings", TestFlags)
bool FTacUserSettingsTest::RunTest(const FString& Parameters)
{
	// The settings file can be edited by hand, so nonsense in it must not reach the game.
	UTacUserSettings* Settings = NewObject<UTacUserSettings>();
	Settings->MouseSensitivity = std::numeric_limits<float>::quiet_NaN();
	Settings->ScopedSensitivity = -5.f;
	Settings->FieldOfView = 400.f;
	Settings->MasterVolume = 30.f;
	Settings->Crosshair.Thickness = 0.f;
	Settings->BuyPresets.Reset();
	Settings->ValidateSettings();
	TestTrue(TEXT("Sensitivity"), FMath::IsFinite(Settings->MouseSensitivity) && Settings->MouseSensitivity > 0.f);
	TestTrue(TEXT("Scoped sensitivity"), Settings->ScopedSensitivity > 0.f);
	TestTrue(TEXT("Field of view"), Settings->FieldOfView >= 80.f && Settings->FieldOfView <= 110.f);
	TestTrue(TEXT("Volume"), Settings->MasterVolume <= 1.f);
	TestTrue(TEXT("Crosshair stays visible"), Settings->Crosshair.Thickness >= 1.f);
	TestEqual(TEXT("Loadouts"), Settings->BuyPresets.Num(), UTacUserSettings::NumPresets);
	return true;
}

#endif
