#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Core/TacTypes.h"
#include "Weapons/TacWeaponProfiles.h"
#include "TacItemDefinition.generated.h"

class ATacWeapon;
class ATacThrownProjectile;
class UMaterialInterface;
class UNiagaraSystem;
class USoundBase;
class UStaticMesh;
class UTacAnimationSet;
class UTexture2D;

/** Anything that can be bought or carried. Instances are data assets, so designers balance without touching code. */
UCLASS(Abstract, BlueprintType)
class FPSGAME_API UTacItemDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (Categories = "Item"))
	FGameplayTag ItemTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	ETacItemCategory Category = ETacItemCategory::Rifle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	ETacEquipSlot Slot = ETacEquipSlot::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0"))
	int32 Price = 0;

	/** Funds awarded for an elimination with this item. Cheap close-range weapons pay more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "0"))
	int32 EliminationReward = 300;

	/** None = both sides may buy it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy")
	ETacSide SideRestriction = ETacSide::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Economy", meta = (ClampMin = "1"))
	int32 MaxCarried = 1;

	/** Side silhouette used by the buy menu, HUD and kill feed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	TObjectPtr<UTexture2D> Icon;

	virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("TacItem"), GetFName()); }

	bool IsAllowedForSide(ETacSide Side) const { return SideRestriction == ETacSide::None || SideRestriction == Side; }
};

/** Looks and sounds shared by everything that can be held. */
USTRUCT(BlueprintType)
struct FTacWeaponPresentation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<UStaticMesh> BodyMesh;

	/** Separate so reload animations can detach it. Optional. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	TObjectPtr<UStaticMesh> MagazineMesh;

	/** Barrel tip in body mesh space (meshes are authored with +X forward and the grip at the origin). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FVector MuzzleOffset = FVector(50., 0., 6.);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FVector EjectionOffset = FVector(8., 2., 6.);

	/**
	 * Where the palm of the left hand touches the weapon, in body mesh space. The hand is moved there with IK, so one
	 * idle clip fits every fore-end. Zero leaves the hand where the clip puts it (sidearms, utility).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FVector SupportPoint = FVector::ZeroVector;

	/** Extra turn of the mesh in the hand, in its own frame: a knife is held point up, not like a pistol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mesh")
	FRotator GripRotation = FRotator::ZeroRotator;

	/** Offset of the first-person arms from the camera in camera space. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "First Person")
	FVector ViewmodelOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> FireSound;

	/** Long-range layer, heard across the map. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> DistantFireSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> EquipSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ReloadOutSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ReloadInSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ReloadChargeSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> MuzzleEffect;

	/** Scales muzzle flash and camera shake: pistols are small, precision rifles are not. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	float EffectScale = 1.f;
};

/** An item that can be held in the hands. */
UCLASS(Abstract, BlueprintType)
class FPSGAME_API UTacWeaponDefinition : public UTacItemDefinition
{
	GENERATED_BODY()

public:
	/** Actor that implements the behaviour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	TSubclassOf<ATacWeapon> WeaponClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	ETacWeaponStance Stance = ETacWeaponStance::Rifle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling", meta = (Units = "s"))
	float EquipTime = 0.8f;

	/** Multiplies every movement speed while held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling", meta = (ClampMin = "0.3", ClampMax = "1.2"))
	float MoveSpeedScale = 0.92f;

	/** Delay between ending a sprint and being able to fire. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Handling", meta = (Units = "s"))
	float SprintRecoveryTime = 0.22f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	TObjectPtr<UTacAnimationSet> Animations;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Presentation")
	FTacWeaponPresentation Presentation;
};

/** Hitscan firearm. */
UCLASS(BlueprintType)
class FPSGAME_API UTacFirearmDefinition : public UTacWeaponDefinition
{
	GENERATED_BODY()

public:
	UTacFirearmDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacFireProfile Fire;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacDamageProfile Damage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacAccuracyProfile Accuracy;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacRecoilProfile Recoil;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacAmmoProfile Ammo;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Firearm")
	FTacScopeProfile Scope;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};

/** Thrown utility. */
UCLASS(BlueprintType)
class FPSGAME_API UTacThrowableDefinition : public UTacWeaponDefinition
{
	GENERATED_BODY()

public:
	UTacThrowableDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	TSubclassOf<ATacThrownProjectile> ProjectileClass;

	/** Release speed of a full overhand throw (primary fire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable", meta = (Units = "cm/s"))
	float ThrowSpeed = 1900.f;

	/** Release speed of a short underhand lob (alt fire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable", meta = (Units = "cm/s"))
	float LobSpeed = 800.f;

	/** Share of the thrower's velocity added to the throw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable")
	float InheritVelocity = 0.6f;

	/** Seconds from release to activation. 0 = activates only on the rules of the projectile class. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable", meta = (Units = "s"))
	float FuseTime = 1.6f;

	/** Seconds between the throw input and the release. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Throwable", meta = (Units = "s"))
	float ReleaseDelay = 0.16f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (Units = "cm"))
	float EffectRadius = 450.f;

	/** Peak damage for explosives, damage per second for area denial. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	float EffectDamage = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0", ClampMax = "1"))
	float ArmorPenetration = 0.55f;

	/** Lifetime of smoke, fire and decoy effects. Peak blind time for flash devices. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (Units = "s"))
	float EffectDuration = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<USoundBase> ActivateSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<USoundBase> LoopSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<USoundBase> BounceSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	TObjectPtr<UNiagaraSystem> ActivateEffect;
};

/** One way of striking with a blade. */
USTRUCT(BlueprintType)
struct FTacMeleeAttack
{
	GENERATED_BODY()

	/** Damage to the front and the flanks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float Damage = 34.f;

	/** Damage when the blade arrives from behind the target. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	float BackDamage = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (Units = "cm"))
	float Range = 150.f;

	/** From the input to the moment the blade arrives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (Units = "s"))
	float WindUp = 0.1f;

	/** From one input of this attack to the next. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (Units = "s"))
	float Interval = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<USoundBase> SwingSound;
};

/** The knife every player carries. Not purchasable, never dropped. */
UCLASS(BlueprintType)
class FPSGAME_API UTacMeleeDefinition : public UTacWeaponDefinition
{
	GENERATED_BODY()

public:
	UTacMeleeDefinition();

	/** Primary fire: quick, repeats while held. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee")
	FTacMeleeAttack Slash;

	/** Alternate fire: slower and committed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee")
	FTacMeleeAttack Thrust;

	/** Half-angle of the cone that is searched for a target, so a strike forgives a little aim. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (Units = "deg", ClampMin = "0", ClampMax = "30"))
	float SearchAngle = 10.f;

	/** A strike counts as from behind when it travels within this angle of the direction the target faces. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (Units = "deg", ClampMin = "0", ClampMax = "90"))
	float BackAngle = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0", ClampMax = "1"))
	float ArmorPenetration = 0.85f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee")
	TObjectPtr<USoundBase> BodyHitSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee")
	TObjectPtr<USoundBase> WallHitSound;
};

/** The Breach Core as carried by an attacker. Not purchasable. */
UCLASS(BlueprintType)
class FPSGAME_API UTacDeviceDefinition : public UTacWeaponDefinition
{
	GENERATED_BODY()

public:
	UTacDeviceDefinition();
};

UENUM(BlueprintType)
enum class ETacGearType : uint8
{
	Vest,
	VestAndHelmet,
	PurgeKit
};

/** Worn equipment: armour and the purge kit. */
UCLASS(BlueprintType)
class FPSGAME_API UTacGearDefinition : public UTacItemDefinition
{
	GENERATED_BODY()

public:
	UTacGearDefinition();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	ETacGearType GearType = ETacGearType::Vest;
};

/**
 * Ordered list of every item in the game. Items are referenced over the network by their index in this list, which
 * keeps purchase requests to one byte and makes it impossible to ask the server for something that is not listed.
 */
UCLASS(BlueprintType)
class FPSGAME_API UTacItemCatalog : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	static constexpr uint8 InvalidIndex = 255;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TArray<TObjectPtr<UTacItemDefinition>> Items;

	/** Sidearm every player spawns with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TObjectPtr<UTacFirearmDefinition> StartingSidearm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TObjectPtr<UTacDeviceDefinition> BreachCore;

	/** Knife every player spawns with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalog")
	TObjectPtr<UTacMeleeDefinition> StartingMelee;

	UTacItemDefinition* GetItem(uint8 Index) const { return Items.IsValidIndex(Index) ? Items[Index] : nullptr; }
	uint8 IndexOf(const UTacItemDefinition* Item) const;
	UTacItemDefinition* FindByTag(const FGameplayTag& Tag) const;
	UTacItemDefinition* FindByName(FName AssetName) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
