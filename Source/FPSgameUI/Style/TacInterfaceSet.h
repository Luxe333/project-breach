#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DeveloperSettings.h"
#include "Subsystems/EngineSubsystem.h"
#include "TacInterfaceSet.generated.h"

class UTexture2D;

/** White symbols, tinted where they are used. */
UENUM(BlueprintType)
enum class ETacGlyph : uint8
{
	None,
	Headshot,
	Wall,
	Smoke,
	Skull,
	Helmet,
	Vest,
	PurgeKit,
	Core,
	Star,
	Chevron,
	Lock,
	Check,
	Cutwater,
	Tidewall,
	Mark,
	Coin,
	Case
};

/** Textures of the interface. Missing entries simply draw nothing. */
UCLASS(BlueprintType)
class FPSGAMEUI_API UTacInterfaceSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface")
	TMap<ETacGlyph, TObjectPtr<UTexture2D>> Glyphs;

	/** Tiling diagonal stripes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface")
	TObjectPtr<UTexture2D> Hatch;

	/** Horizontal bar that fades out at both ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface")
	TObjectPtr<UTexture2D> Fade;

	/** Pictures for the map selection, by short map name. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interface")
	TMap<FName, TObjectPtr<UTexture2D>> MapPreviews;

	UTexture2D* FindGlyph(ETacGlyph Glyph) const;
};

/** Project Settings > Game > Tactical Shooter Interface. */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Tactical Shooter Interface"))
class FPSGAMEUI_API UTacInterfaceSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, Category = "Content")
	TSoftObjectPtr<UTacInterfaceSet> InterfaceSet;
};

/** Loads the interface set once and keeps it alive. */
UCLASS()
class FPSGAMEUI_API UTacInterface : public UEngineSubsystem
{
	GENERATED_BODY()

public:
	/** Never fails: without the asset an empty set is returned. */
	static const UTacInterfaceSet& Get();

private:
	UPROPERTY(Transient)
	TObjectPtr<const UTacInterfaceSet> Loaded;
};
