#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "Subsystems/EngineSubsystem.h"
#include "TacContent.generated.h"

class UTacCosmeticsCatalog;
class UTacFactionDefinition;
class UTacHitboxSet;
class UTacInputConfig;
class UTacItemCatalog;
class UTacMatchRules;
class UTacMovementConfig;
class UTacPresentationSet;
class UTacSurfaceLibrary;

/**
 * Loads the content referenced by the project settings once and keeps it alive.
 *
 * Accessors never return null: if an asset is missing the class defaults are used, so gameplay code (and headless
 * tests) always runs against a complete configuration.
 */
UCLASS()
class FPSGAME_API UTacContent : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	static UTacContent& Get();

	const UTacItemCatalog& GetCatalog();
	const UTacMatchRules& GetDefaultRules();
	const UTacMovementConfig& GetMovement();
	const UTacInputConfig& GetInput();
	const UTacPresentationSet& GetPresentation();
	const UTacSurfaceLibrary& GetSurfaces();
	const UTacHitboxSet& GetHitboxes();
	const UTacFactionDefinition& GetFaction(ETacSide Side);
	const UTacCosmeticsCatalog& GetCosmetics();

private:
	template <typename T>
	const T& Resolve(TObjectPtr<const T>& Cache, const TSoftObjectPtr<T>& Source);

	UPROPERTY(Transient)
	TObjectPtr<const UTacItemCatalog> Catalog;

	UPROPERTY(Transient)
	TObjectPtr<const UTacMatchRules> Rules;

	UPROPERTY(Transient)
	TObjectPtr<const UTacMovementConfig> Movement;

	UPROPERTY(Transient)
	TObjectPtr<const UTacInputConfig> Input;

	UPROPERTY(Transient)
	TObjectPtr<const UTacPresentationSet> Presentation;

	UPROPERTY(Transient)
	TObjectPtr<const UTacSurfaceLibrary> Surfaces;

	UPROPERTY(Transient)
	TObjectPtr<const UTacHitboxSet> Hitboxes;

	UPROPERTY(Transient)
	TObjectPtr<const UTacFactionDefinition> AttackFaction;

	UPROPERTY(Transient)
	TObjectPtr<const UTacFactionDefinition> DefenseFaction;

	UPROPERTY(Transient)
	TObjectPtr<const UTacCosmeticsCatalog> Cosmetics;
};
