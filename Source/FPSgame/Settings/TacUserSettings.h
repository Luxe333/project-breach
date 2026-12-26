#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "TacUserSettings.generated.h"

USTRUCT(BlueprintType)
struct FTacCrosshairSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	FLinearColor Color = FLinearColor(0.25f, 1.f, 0.85f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	float Gap = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	float Length = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	float Thickness = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	bool bDot = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	bool bOutline = true;

	/** Opens with the real inaccuracy of the weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Crosshair")
	bool bDynamic = true;
};

/** A saved shopping list for the buy menu. Items are catalog asset names in purchase order. */
USTRUCT(BlueprintType)
struct FTacBuyPreset
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Preset")
	FString Name;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Preset")
	TArray<FName> Items;
};

/** Per-user options, stored in GameUserSettings.ini together with the engine's video settings. */
UCLASS(Config = GameUserSettings, ConfigDoNotCheckDefaults)
class FPSGAME_API UTacUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UTacUserSettings();

	static UTacUserSettings& Get();

	/** Degrees the view turns per mouse count at sensitivity 1. */
	static constexpr float DegreesPerCount = 0.0225f;
	static constexpr int32 NumPresets = 3;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Mouse")
	float MouseSensitivity = 2.f;

	/** Multiplier while zoomed. 1 keeps the on-screen speed identical. */
	UPROPERTY(Config, BlueprintReadWrite, Category = "Mouse")
	float ScopedSensitivity = 1.f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Mouse")
	bool bInvertMouse = false;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Controls")
	bool bToggleCrouch = false;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Controls")
	bool bToggleWalk = false;

	/** Horizontal, in degrees. */
	UPROPERTY(Config, BlueprintReadWrite, Category = "Video")
	float FieldOfView = 100.f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Video")
	bool bShowPerformance = false;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Audio")
	float MasterVolume = 0.8f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Audio")
	float EffectsVolume = 1.f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Audio")
	float InterfaceVolume = 0.8f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Audio")
	float AnnouncerVolume = 0.9f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Audio")
	float AmbienceVolume = 0.6f;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Crosshair")
	FTacCrosshairSettings Crosshair;

	/** Binding name to key, only for bindings that differ from the default. */
	UPROPERTY(Config)
	TMap<FName, FKey> KeyOverrides;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Loadout")
	TArray<FTacBuyPreset> BuyPresets;

	UPROPERTY(Config, BlueprintReadWrite, Category = "Profile")
	FString PlayerName;

	/** Records a replay of every match hosted on this computer. */
	UPROPERTY(Config, BlueprintReadWrite, Category = "Profile")
	bool bRecordMatches = false;

	/** Set once the quality levels have been chosen by measuring the machine. */
	UPROPERTY(Config)
	bool bGraphicsDetected = false;

	/** Measures CPU and GPU on the very first start and picks matching quality levels. Takes about a second. */
	void DetectGraphicsOnce();

	/** The level all quality groups share, or INDEX_NONE. Unlike the engine's version it ignores the render scale. */
	int32 GetSharedQualityLevel() const;

	/** Pushes volumes to the audio engine and key bindings to the local player. */
	void ApplyRuntimeSettings(UWorld* World) const;

	//~ UGameUserSettings
	virtual void SetToDefaults() override;
	virtual void ValidateSettings() override;

private:
	void ResetGameplayOptions();
	void EnsurePresets();
};
