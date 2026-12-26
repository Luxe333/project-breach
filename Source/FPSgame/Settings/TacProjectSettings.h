#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "TacProjectSettings.generated.h"

class AHUD;
class UTacCosmeticsCatalog;
class UTacFactionDefinition;
class UTacHitboxSet;
class UTacInputConfig;
class UTacItemCatalog;
class UTacMatchRules;
class UTacMovementConfig;
class UTacPresentationSet;
class UTacSurfaceLibrary;

USTRUCT(BlueprintType)
struct FTacMapEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Map", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath Map;
};

/**
 * Project Settings > Game > Tactical Shooter. The single place that ties code to content.
 * The game's title lives here and nowhere else.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tactical Shooter"))
class FPSGAME_API UTacProjectSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UTacProjectSettings& Get() { return *GetDefault<UTacProjectSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** Working title. Every screen reads this value. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText GameTitle = NSLOCTEXT("Tac", "GameTitle", "PROJECT BREACH");

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText CurrencySuffix = NSLOCTEXT("Tac", "Currency", "SC");

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacItemCatalog> ItemCatalog;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacMatchRules> DefaultRules;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacMovementConfig> Movement;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacInputConfig> Input;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacPresentationSet> Presentation;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacSurfaceLibrary> Surfaces;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacHitboxSet> Hitboxes;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacFactionDefinition> AttackFaction;

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacFactionDefinition> DefenseFaction;

	/** Weapon finishes, cases and the coin rules. */
	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacCosmeticsCatalog> Cosmetics;

	/** Soft so the gameplay module never links against the UI module. */
	UPROPERTY(Config, EditAnywhere, Category = "Classes", meta = (MetaClass = "/Script/Engine.HUD"))
	FSoftClassPath MatchHUDClass = FSoftClassPath(TEXT("/Script/FPSgameUI.TacMatchHUD"));

	UPROPERTY(Config, EditAnywhere, Category = "Classes", meta = (MetaClass = "/Script/Engine.HUD"))
	FSoftClassPath MenuHUDClass = FSoftClassPath(TEXT("/Script/FPSgameUI.TacMenuHUD"));

	UPROPERTY(Config, EditAnywhere, Category = "Classes", meta = (MetaClass = "/Script/Engine.HUD"))
	FSoftClassPath ReplayHUDClass = FSoftClassPath(TEXT("/Script/FPSgameUI.TacReplayHUD"));

	/** Every playable map, in the order of the menu. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps")
	TArray<FTacMapEntry> Maps;

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Maps", meta = (AllowedClasses = "/Script/Engine.World"))
	FSoftObjectPath MenuMap = FSoftObjectPath(TEXT("/Game/Tac/Maps/L_Menu.L_Menu"));

	/** How far into the past the server will rewind for a shot. Longer favours high-latency shooters. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (Units = "s", ClampMin = "0", ClampMax = "0.5"))
	float MaxLagCompensation = 0.25f;

	/** Tolerated jitter for fire-rate, reload and equip checks. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (Units = "s", ClampMin = "0", ClampMax = "0.3"))
	float ActionTimeTolerance = 0.1f;

	/** Distance a client-reported muzzle origin may differ from the server's view of the shooter. */
	UPROPERTY(Config, EditAnywhere, Category = "Network", meta = (Units = "cm"))
	float OriginTolerance = 120.f;
};
