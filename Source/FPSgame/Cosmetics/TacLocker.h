#pragma once

#include "CoreMinimal.h"
#include "Cosmetics/TacCosmetics.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TacLocker.generated.h"

class UTacWeaponDefinition;

/** One finish in the player's possession. Duplicates are separate items. */
USTRUCT(BlueprintType)
struct FTacOwnedSkin
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Locker")
	FGuid Id;

	/** Asset name of the finish, stable across catalog changes. */
	UPROPERTY(BlueprintReadOnly, Category = "Locker")
	FName Skin;

	UPROPERTY(BlueprintReadOnly, Category = "Locker")
	FName FromCase;

	UPROPERTY(BlueprintReadOnly, Category = "Locker")
	FDateTime AcquiredUtc;
};

/** Everything the locker stores. Saved as JSON. */
USTRUCT()
struct FTacLockerData
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Coins = 0;

	/** Oldest first. */
	UPROPERTY()
	TArray<FTacOwnedSkin> Items;

	/** Weapon asset name -> finish asset name. */
	UPROPERTY()
	TMap<FName, FName> Equipped;

	UPROPERTY()
	int32 CoinsEarned = 0;

	UPROPERTY()
	int32 RoundsRewarded = 0;

	UPROPERTY()
	int32 CasesOpened = 0;
};

UENUM()
enum class ETacUnboxResult : uint8
{
	Success,
	NotEnoughCoins,
	EmptyCase
};

/**
 * Coins, owned finishes and what is equipped, as plain logic over FTacLockerData. Separate from the subsystem so tests
 * can run it against a scratch file.
 */
class FPSGAME_API FTacLocker
{
public:
	explicit FTacLocker(const FString& InPath);

	void Load();
	bool Save() const;

	const FTacLockerData& GetData() const { return Data; }
	int32 GetCoins() const { return Data.Coins; }

	/** Earned coins. Negative amounts are ignored. */
	void AddCoins(int32 Amount, bool bFromRound);
	ETacUnboxResult OpenCase(const UTacCaseDefinition& Case, FRandomStream& Random, FTacOwnedSkin& OutItem);
	/** Adds a finish without a case. Development tools and tests only. */
	const FTacOwnedSkin& Grant(const UTacSkinDefinition& Skin);
	/** Gives the coins of the item's rarity back. Returns them, 0 if the item is unknown. */
	int32 Scrap(const FGuid& Id, const UTacCosmeticsCatalog& Catalog);

	/** Only finishes the player owns can be equipped. */
	bool Equip(const UTacSkinDefinition& Skin);
	void Unequip(const UTacWeaponDefinition& Weapon);
	FName GetEquipped(const UTacWeaponDefinition& Weapon) const;
	int32 CountOwned(FName Skin) const;
	const FTacOwnedSkin* FindItem(const FGuid& Id) const;

	/** What the server needs to dress this player's weapons. */
	TArray<FTacSkinChoice> BuildChoices(const UTacCosmeticsCatalog& Catalog, const class UTacItemCatalog& Items) const;

private:
	FString Path;
	FTacLockerData Data;
};

/**
 * The player's locker on this computer.
 *
 * Limitation, stated where it is shown: there is no backend, so coins and finishes live in a JSON file below Saved that
 * its owner can edit. Nothing here is proof of anything, and nothing here can be traded or bought with money.
 */
UCLASS()
class FPSGAME_API UTacLockerSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UTacLockerSubsystem* Get(const UObject* WorldContext);
	static FString GetDefaultPath();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	FTacLocker& GetLocker() { return *Locker; }
	const FTacLocker& GetLocker() const { return *Locker; }

	//~ Changes. Each one is saved immediately and announced through OnChanged.
	void AwardRoundCoins(int32 Amount);
	/** Development tools only: coins that were not earned in a round. */
	void GrantCoins(int32 Amount);
	void GrantSkin(const UTacSkinDefinition& Skin);
	ETacUnboxResult OpenCase(const UTacCaseDefinition& Case, FTacOwnedSkin& OutItem);
	int32 Scrap(const FGuid& Id);
	bool Equip(const UTacSkinDefinition& Skin);
	void Unequip(const UTacWeaponDefinition& Weapon);

	const UTacSkinDefinition* GetEquippedSkin(const UTacWeaponDefinition& Weapon) const;

	FSimpleMulticastDelegate OnChanged;

	/** Coins of the last round, for the end-of-round screen. Reset when a match starts. */
	int32 GetLastRoundCoins() const { return LastRoundCoins; }
	int32 GetMatchCoins() const { return MatchCoins; }
	void ResetMatchCoins() { LastRoundCoins = MatchCoins = 0; }

private:
	void Commit();

	TUniquePtr<FTacLocker> Locker;
	FRandomStream Random;
	int32 LastRoundCoins = 0;
	int32 MatchCoins = 0;
};
