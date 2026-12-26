#include "Settings/TacUserSettings.h"

#include "Core/TacContent.h"
#include "Data/TacPresentationSet.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Player/TacPlayerController.h"

UTacUserSettings::UTacUserSettings()
{
	EnsurePresets();
}

UTacUserSettings& UTacUserSettings::Get()
{
	UTacUserSettings* Settings = GEngine ? Cast<UTacUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
	// Commandlets and misconfigured projects still get a usable object.
	return Settings ? *Settings : *GetMutableDefault<UTacUserSettings>();
}

void UTacUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	ResetGameplayOptions();
}

void UTacUserSettings::ResetGameplayOptions()
{
	MouseSensitivity = 2.f;
	ScopedSensitivity = 1.f;
	bInvertMouse = false;
	bToggleCrouch = false;
	bToggleWalk = false;
	FieldOfView = 100.f;
	bShowPerformance = false;
	bRecordMatches = false;
	MasterVolume = 0.8f;
	EffectsVolume = 1.f;
	InterfaceVolume = 0.8f;
	AnnouncerVolume = 0.9f;
	AmbienceVolume = 0.6f;
	Crosshair = FTacCrosshairSettings();
	KeyOverrides.Reset();
	BuyPresets.Reset();
	EnsurePresets();
}

void UTacUserSettings::EnsurePresets()
{
	if (BuyPresets.Num() == NumPresets)
	{
		return;
	}
	const auto Make = [](const TCHAR* Name, std::initializer_list<const TCHAR*> Items)
	{
		FTacBuyPreset Preset;
		Preset.Name = Name;
		for (const TCHAR* Item : Items)
		{
			Preset.Items.Add(Item);
		}
		return Preset;
	};
	BuyPresets.Reset();
	BuyPresets.Add(Make(TEXT("Standard"), { TEXT("DA_PetrelAR"), TEXT("DA_HullVestHelm"), TEXT("DA_Fogbank"), TEXT("DA_Arcflash"), TEXT("DA_Rivet") }));
	BuyPresets.Add(Make(TEXT("Close quarters"), { TEXT("DA_Turnstone50"), TEXT("DA_HullVestHelm"), TEXT("DA_Arcflash"), TEXT("DA_Arcflash") }));
	BuyPresets.Add(Make(TEXT("Long watch"), { TEXT("DA_AlbatrossLR"), TEXT("DA_HullVest"), TEXT("DA_Fogbank") }));
}

void UTacUserSettings::ValidateSettings()
{
	Super::ValidateSettings();

	// The file is user editable, so treat every value as untrusted.
	const auto Sanitize = [](float& Value, float Min, float Max, float Fallback)
	{
		Value = FMath::IsFinite(Value) ? FMath::Clamp(Value, Min, Max) : Fallback;
	};
	Sanitize(MouseSensitivity, 0.05f, 20.f, 2.f);
	Sanitize(ScopedSensitivity, 0.1f, 3.f, 1.f);
	Sanitize(FieldOfView, 80.f, 110.f, 100.f);
	Sanitize(MasterVolume, 0.f, 1.f, 0.8f);
	Sanitize(EffectsVolume, 0.f, 1.f, 1.f);
	Sanitize(InterfaceVolume, 0.f, 1.f, 0.8f);
	Sanitize(AnnouncerVolume, 0.f, 1.f, 0.9f);
	Sanitize(AmbienceVolume, 0.f, 1.f, 0.6f);
	Sanitize(Crosshair.Gap, 0.f, 30.f, 4.f);
	Sanitize(Crosshair.Length, 0.f, 40.f, 6.f);
	Sanitize(Crosshair.Thickness, 1.f, 10.f, 2.f);
	EnsurePresets();
}

void UTacUserSettings::DetectGraphicsOnce()
{
	// Automated runs need the same picture on every machine.
	if (bGraphicsDetected || !FApp::CanEverRender() || FApp::IsUnattended())
	{
		return;
	}
	bGraphicsDetected = true;
	RunHardwareBenchmark();
	ApplyHardwareBenchmarkResults();
	UE_LOG(LogTac, Log, TEXT("Graphics detected: CPU %.0f, GPU %.0f, level %d"), GetLastCPUBenchmarkResult(), GetLastGPUBenchmarkResult(), GetSharedQualityLevel());
}

int32 UTacUserSettings::GetSharedQualityLevel() const
{
	const int32 Levels[] = { GetViewDistanceQuality(), GetAntiAliasingQuality(), GetShadowQuality(), GetTextureQuality(), GetVisualEffectQuality(), GetPostProcessingQuality(), GetShadingQuality() };
	for (const int32 Level : Levels)
	{
		if (Level != Levels[0])
		{
			return INDEX_NONE;
		}
	}
	return Levels[0];
}

void UTacUserSettings::ApplyRuntimeSettings(UWorld* World) const
{
	if (!World)
	{
		return;
	}

	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	if (USoundMix* Mix = Presentation.VolumeMix)
	{
		const TPair<USoundClass*, float> Volumes[] = {
			{ Presentation.MasterClass, MasterVolume },
			{ Presentation.EffectsClass, EffectsVolume },
			{ Presentation.InterfaceClass, InterfaceVolume },
			{ Presentation.AnnouncerClass, AnnouncerVolume },
			{ Presentation.AmbienceClass, AmbienceVolume }
		};
		for (const TPair<USoundClass*, float>& Entry : Volumes)
		{
			if (Entry.Key)
			{
				// Only the class itself: the master class already scales its children.
				UGameplayStatics::SetSoundMixClassOverride(World, Mix, Entry.Key, FMath::Max(Entry.Value, 0.0001f), 1.f, 0.f, Entry.Key == Presentation.MasterClass);
			}
		}
		UGameplayStatics::PushSoundMixModifier(World, Mix);
	}

	if (ATacPlayerController* Controller = Cast<ATacPlayerController>(World->GetFirstPlayerController()))
	{
		Controller->RebuildInputMappings();
	}
}
