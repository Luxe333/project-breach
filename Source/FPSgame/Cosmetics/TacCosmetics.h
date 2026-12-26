#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "TacCosmetics.generated.h"

class UMaterialInterface;
class USoundBase;
class UTacWeaponDefinition;

/**
 * How rare a finish is. The names follow the sea, from the smallest disturbance to the largest, and every tier has
 * its own colour in the interface (TacStyle::GetRarityColor).
 */
UENUM(BlueprintType)
enum class ETacRarity : uint8
{
	Ripple,
	Swell,
	Surge,
	Breaker,
	Maelstrom,
	Count UMETA(Hidden)
};

/** One equipped finish as sent to the server: item and skin by their catalog index. */
USTRUCT()
struct FTacSkinChoice
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Item = 255;

	UPROPERTY()
	uint16 Skin = 0xFFFF;

	bool operator==(const FTacSkinChoice& Other) const { return Item == Other.Item && Skin == Other.Skin; }
};

/**
 * A finish for one weapon. Purely cosmetic: it replaces materials and nothing else, so no finish can ever change how
 * a weapon handles or how visible its holder is.
 */
UCLASS(BlueprintType)
class FPSGAME_API UTacSkinDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin", meta = (MultiLine = "true"))
	FText Description;

	/** The weapon this finish fits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	TObjectPtr<UTacWeaponDefinition> Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	ETacRarity Rarity = ETacRarity::Ripple;

	/** Replaces the materials of the weapon meshes slot by slot (0 body, 1 metal, 2 accent, 3 dark, 4 optic). Empty entries keep the standard finish. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	TArray<TObjectPtr<UMaterialInterface>> Materials;

	/** User interface material that fills the weapon's silhouette with the same pattern. Its texture parameter "Silhouette" receives the item icon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	TObjectPtr<UMaterialInterface> Swatch;

	/** Dominant colour, for places too small to show the pattern. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Skin")
	FLinearColor Tint = FLinearColor::Gray;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("TacSkin"), GetFName()); }
};

/** A sealed case: costs coins, holds one random finish from its list. */
UCLASS(BlueprintType)
class FPSGAME_API UTacCaseDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTacCaseDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case", meta = (ClampMin = "0"))
	int32 Price = 50;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case")
	TArray<TObjectPtr<UTacSkinDefinition>> Skins;

	/** Relative chance of each rarity, in the order of ETacRarity. Rarities without a finish in this case are skipped. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case")
	TArray<float> RarityWeights;

	/** Colour of the case itself in the interface. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Case")
	FLinearColor Color = FLinearColor(0.2f, 0.6f, 0.6f);

	/** Probability of each rarity, exactly as Roll uses it. Sums to 1 unless the case is empty. */
	TArray<float> GetOdds() const;

	/** Draws one finish. Null only for an empty case. */
	const UTacSkinDefinition* Roll(FRandomStream& Random) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("TacCase"), GetFName()); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/**
 * Every finish and case, and the rules of the coin economy. Finishes travel over the network as their index in Skins,
 * so the list order must be the same on server and clients (it is: both run the same build).
 */
UCLASS(BlueprintType)
class FPSGAME_API UTacCosmeticsCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTacCosmeticsCatalog();

	static constexpr uint16 NoSkin = 0xFFFF;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TArray<TObjectPtr<UTacSkinDefinition>> Skins;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TArray<TObjectPtr<UTacCaseDefinition>> Cases;

	/** Coins for taking part in a round, whatever happened in it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coins", meta = (ClampMin = "0"))
	int32 RoundCoins = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coins", meta = (ClampMin = "0"))
	int32 CoinsPerKill = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coins", meta = (ClampMin = "0"))
	int32 MaxRoundCoins = 15;

	/** Coins returned for scrapping a finish, in the order of ETacRarity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coins")
	TArray<int32> ScrapValues;

	/** Share of bot weapons that carry a random finish, so finishes can be seen (and picked up) in matches. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bots", meta = (ClampMin = "0", ClampMax = "1"))
	float BotSkinChance = 0.35f;

	//~ Sounds of the case opening
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TObjectPtr<USoundBase> UnsealSound;

	/** One click of the gauge needle passing a mark. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TObjectPtr<USoundBase> TickSound;

	/** Reveal, in the order of ETacRarity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TArray<TObjectPtr<USoundBase>> RevealSounds;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Sounds")
	TObjectPtr<USoundBase> CoinSound;

	const UTacSkinDefinition* GetSkin(uint16 Index) const { return Skins.IsValidIndex(Index) ? Skins[Index].Get() : nullptr; }
	uint16 IndexOf(const UTacSkinDefinition* Skin) const;
	const UTacSkinDefinition* FindSkin(FName AssetName) const;
	const UTacCaseDefinition* FindCase(FName AssetName) const;

	/** Coins for one round with this many eliminations. */
	int32 ComputeRoundCoins(int32 Kills) const;
	int32 GetScrapValue(ETacRarity Rarity) const;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("TacCosmetics"), GetFName()); }

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

namespace TacCosmetics
{
	FPSGAME_API FText GetRarityName(ETacRarity Rarity);

	/** Applies a finish (or the standard look, for null) to the meshes of one weapon. */
	FPSGAME_API void ApplySkin(const UTacSkinDefinition* Skin, TConstArrayView<class UMeshComponent*> Meshes);
}
