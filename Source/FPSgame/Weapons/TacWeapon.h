#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/TacTypes.h"
#include "TacWeapon.generated.h"

class ATacCharacter;
class UStaticMeshComponent;
class UTacItemDefinition;
class UTacSkinDefinition;
class UTacWeaponDefinition;

/**
 * Base class of everything a character can hold.
 *
 * A weapon actor owns behaviour and state. All numbers come from its definition asset. Equip state is predicted by
 * the owning client and mirrored by the server; the active weapon itself is replicated by UTacInventoryComponent.
 */
UCLASS(Abstract)
class FPSGAME_API ATacWeapon : public AActor
{
	GENERATED_BODY()

public:
	/** Bone socket of the right hand that holds every weapon. */
	static const FName GripSocket;

	ATacWeapon();

	static constexpr uint16 NoSkin = 0xFFFF;

	/** Authority only, before FinishSpawning. */
	void InitializeWeapon(const UTacWeaponDefinition* InDefinition, uint16 InSkin = NoSkin, bool bInSkinLocked = false);

	/** Authority: changes the finish. Locked finishes came with a weapon picked up from someone else and stay on it. */
	void SetSkin(uint16 InSkin, bool bLock);
	uint16 GetSkinIndex() const { return Skin; }
	bool IsSkinLocked() const { return bSkinLocked; }
	/** The finish, if it fits this weapon. */
	const UTacSkinDefinition* GetSkin() const;

	const UTacWeaponDefinition* GetDefinition() const { return Definition; }
	ATacCharacter* GetCharacter() const;

	//~ Equip
	virtual void OnEquipped();
	virtual void OnUnequipped();
	bool IsEquipped() const { return bEquipped; }

	/** Draw animation finished. The server applies a small tolerance so that network jitter never eats an input. */
	bool IsReady() const;

	/** 0..1 progress of the draw. */
	float GetEquipAlpha() const;

	//~ Input, called on the owning client (or on the server for bots).
	virtual void StartFire() {}
	virtual void StopFire() {}
	virtual void StartAltFire() {}
	virtual void StopAltFire() {}
	virtual void RequestReload() {}

	//~ Queries
	virtual bool IsReloading() const { return false; }
	virtual float GetReloadAlpha() const { return 0.f; }
	virtual bool IsScoped() const { return false; }
	virtual float GetMoveSpeedScale() const;
	virtual bool CanBeDropped() const { return false; }

	/** Half-angle of the current cone in degrees, for the crosshair. */
	virtual float GetCurrentSpread() const { return 0.f; }

	/** Everything loaded and ready, e.g. at round start. Authority only. */
	virtual void Refill() {}

	/** Puts both meshes into the hands. Repeated when the body, and with it the socket, changes. */
	void RefreshAttachment();

	/** World position of the barrel tip, on the mesh the local viewer actually sees. */
	FVector GetMuzzleLocation() const;

	UStaticMeshComponent* GetWorldMesh() const { return WorldBody; }
	UStaticMeshComponent* GetViewMesh() const { return ViewBody; }
	UStaticMeshComponent* GetViewMagazine() const { return ViewMagazine; }

	//~ AActor
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void PostInitializeComponents() override;
	virtual void OnRep_Owner() override;
	virtual void Destroyed() override;

protected:
	virtual void BeginPlay() override;

	/** True on the machine whose input drives this weapon: the owning client, or the server for bots and hosts. */
	bool IsLocallyControlled() const;

	/** Server view of "now" for validating client actions. */
	double GetNow() const;
	static float GetTimeTolerance();

	/** Plays a sound at the weapon. 2D for the local player so it is never smeared by their own movement. */
	void PlayWeaponSound(class USoundBase* Sound, float Volume = 1.f) const;

	virtual void OnDefinitionReady() {}

private:
	UFUNCTION()
	void OnRep_Definition();

	UFUNCTION()
	void OnRep_Skin();

	void UpdateVisibility();

protected:
	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	TObjectPtr<const UTacWeaponDefinition> Definition;

	bool bEquipped = false;
	double EquipFinishTime = 0.0;

	/** Index into the cosmetics catalog. */
	UPROPERTY(ReplicatedUsing = OnRep_Skin)
	uint16 Skin = NoSkin;

	bool bSkinLocked = false;

private:
	/** Third person: attached to the body, hidden from the viewer it belongs to. */
	UPROPERTY(VisibleAnywhere, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> WorldBody;

	UPROPERTY(VisibleAnywhere, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> WorldMagazine;

	/** First person: attached to the arms, visible only through their owner's eyes. */
	UPROPERTY(VisibleAnywhere, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> ViewBody;

	UPROPERTY(VisibleAnywhere, Category = "Weapon")
	TObjectPtr<UStaticMeshComponent> ViewMagazine;
};
