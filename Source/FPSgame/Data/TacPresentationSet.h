#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "Core/TacTypes.h"
#include "TacPresentationSet.generated.h"

class UMaterialInterface;
class UNiagaraSystem;
class USkeletalMesh;
class USoundAttenuation;
class USoundBase;
class USoundClass;
class USoundMix;
class UStaticMesh;

/** How one physical surface reacts to bullets and boots. */
USTRUCT(BlueprintType)
struct FTacSurfaceResponse
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surface")
	TEnumAsByte<EPhysicalSurface> Surface = SurfaceType_Default;

	/**
	 * Penetration cost per centimetre relative to concrete. 0.2 = five times easier to shoot through.
	 * Anything at or above 100 stops every bullet.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics")
	float PenetrationResistance = 1.f;

	/** Share of damage lost per centimetre of material, on top of the fixed entry loss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ballistics")
	float DamageLossPerCm = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UNiagaraSystem> ImpactEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effects")
	TObjectPtr<UMaterialInterface> ImpactDecal;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> ImpactSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Audio")
	TObjectPtr<USoundBase> FootstepSound;
};

UCLASS(BlueprintType)
class FPSGAME_API UTacSurfaceLibrary : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UTacSurfaceLibrary();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Surfaces")
	TArray<FTacSurfaceResponse> Surfaces;

	/** Never fails: unknown surfaces resolve to the default entry. */
	const FTacSurfaceResponse& Find(EPhysicalSurface Surface) const;
};

USTRUCT(BlueprintType)
struct FTacCue
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue", meta = (Categories = "Announce"))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cue")
	TObjectPtr<USoundBase> Sound;
};

/** Project-wide sounds and effects that do not belong to one weapon. Purely cosmetic; safe to be missing. */
UCLASS(BlueprintType)
class FPSGAME_API UTacPresentationSet : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Announcer")
	TArray<FTacCue> Cues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<USoundBase> UIClick;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<USoundBase> UIHover;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<USoundBase> UIPurchase;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TObjectPtr<USoundBase> UIDenied;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<USoundBase> HitConfirm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<USoundBase> HeadshotConfirm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<USoundBase> EliminationConfirm;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<USoundBase> DryFire;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<USoundBase> BulletFlyby;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<UNiagaraSystem> TracerEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<USoundBase> JumpSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<USoundBase> LandSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<USoundBase> DeathSound;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<USoundBase> CoreBeep;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<USoundBase> CoreInteractLoop;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<USoundBase> CoreDetonation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UNiagaraSystem> CoreDetonationEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	TObjectPtr<UStaticMesh> CoreMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Utility")
	TObjectPtr<UMaterialInterface> SmokeMaterial;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Utility")
	TObjectPtr<UStaticMesh> SmokePuffMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Utility")
	TObjectPtr<UNiagaraSystem> FireEffect;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Utility")
	TObjectPtr<USoundBase> FlashRing;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attenuation")
	TObjectPtr<USoundAttenuation> FootstepAttenuation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attenuation")
	TObjectPtr<USoundAttenuation> WeaponAttenuation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attenuation")
	TObjectPtr<USoundAttenuation> DistantAttenuation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attenuation")
	TObjectPtr<USoundAttenuation> ObjectiveAttenuation;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundMix> VolumeMix;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundClass> MasterClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundClass> EffectsClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundClass> InterfaceClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundClass> AnnouncerClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Mix")
	TObjectPtr<USoundClass> AmbienceClass;

	USoundBase* FindCue(const FGameplayTag& Tag) const;
};

/** A static mesh worn by a faction, attached to a bone of the third-person body. */
USTRUCT(BlueprintType)
struct FTacGearPiece
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	FName Bone = TEXT("head");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	FTransform Offset;

	/** Only shown while the wearer owns a helmet, so armour can be read from a distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gear")
	bool bRequiresHelmet = false;
};

/** Identity of one of the two sides. */
UCLASS(BlueprintType)
class FPSGAME_API UTacFactionDefinition : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	ETacSide Side = ETacSide::Attack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction", meta = (MultiLine = "true"))
	FText Description;

	/** Notes for casting and recording. No voice lines ship yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faction", meta = (MultiLine = "true"))
	FText VoiceDirection;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor PrimaryColor = FLinearColor::White;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<USkeletalMesh> BodyMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UMaterialInterface>> BodyMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TObjectPtr<USkeletalMesh> ArmsMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<TObjectPtr<UMaterialInterface>> ArmsMaterials;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TArray<FTacGearPiece> Gear;
};
