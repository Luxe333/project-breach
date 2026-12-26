#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TacTypes.h"
#include "TacInventoryComponent.generated.h"

class ATacCharacter;
class ATacWeapon;
class UTacGearDefinition;
class UTacItemDefinition;
class UTacThrowableDefinition;
class UTacWeaponDefinition;

/** One carried item, detached from its actor so it can survive a respawn. */
USTRUCT()
struct FTacLoadoutItem
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UTacWeaponDefinition> Definition;

	/** Throwables only. */
	UPROPERTY()
	int32 Count = 1;

	UPROPERTY()
	uint16 Skin = 0xFFFF;

	/** The finish came with the weapon and is kept; otherwise the owner's current choice is applied again. */
	UPROPERTY()
	bool bSkinLocked = false;
};

/** Everything a player keeps when they survive a round. Ammunition is refilled, so it is not part of it. */
USTRUCT()
struct FTacLoadout
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<FTacLoadoutItem> Items;

	UPROPERTY()
	float Armor = 0.f;

	UPROPERTY()
	bool bHelmet = false;

	UPROPERTY()
	bool bPurgeKit = false;
};

/** Server's order to the owner to draw a weapon. The serial makes repeated orders for the same weapon distinguishable. */
USTRUCT()
struct FTacEquipOrder
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<ATacWeapon> Weapon;

	UPROPERTY()
	uint8 Serial = 0;
};

DECLARE_MULTICAST_DELEGATE(FTacInventoryChangedSignature);

/**
 * Weapons and gear of one character.
 *
 * The server owns the contents. Which weapon is in hand is predicted by the owner and replicated to everybody else.
 */
UCLASS(ClassGroup = (Tactical), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UTacInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacInventoryComponent();

	//~ Authority
	/**
	 * Adds an item, replacing whatever occupied its slot. The replaced weapon is dropped. Returns null if it cannot be carried.
	 * SkinOverride < 0 dresses the weapon in the finish its new owner chose; anything else is kept as given (picked up weapons).
	 */
	ATacWeapon* GiveWeapon(const UTacWeaponDefinition* Definition, int32 Count = 1, bool bDropReplaced = true, int32 SkinOverride = -1);
	/** The owner changed their finishes: weapons they were issued follow, weapons they picked up keep theirs. */
	void RefreshSkins();
	void RemoveWeapon(ATacWeapon* Weapon);
	/** Throws the weapon forward as a pickup. */
	bool DropWeapon(ATacWeapon* Weapon, const FVector& Impulse);
	/** Death: primary (or sidearm), one utility item and the device hit the floor, everything else is gone (the knife too). */
	void DropEverything();
	void SetPurgeKit(bool bInHasKit);
	FTacLoadout CaptureLoadout() const;
	void ApplyLoadout(const FTacLoadout& Loadout);
	/** Draws the most useful weapon. */
	void EquipBest();
	void DestroyAll();

	//~ Owner input (or server for bots)
	void EquipSlot(ETacEquipSlot Slot);
	void EquipWeapon(ATacWeapon* Weapon);
	void CycleWeapon(int32 Direction);
	void EquipLast();
	void RequestDrop();

	//~ Queries
	ATacWeapon* GetActiveWeapon() const { return ActiveWeapon; }
	const TArray<TObjectPtr<ATacWeapon>>& GetWeapons() const { return Weapons; }
	ATacWeapon* FindInSlot(ETacEquipSlot Slot) const;
	ATacWeapon* FindByDefinition(const UTacItemDefinition* Definition) const;
	int32 GetUtilityCount() const;
	bool HasPurgeKit() const { return bPurgeKit; }

	/** Could GiveWeapon succeed? Shared by the purchase check and the buy menu. */
	bool CanCarry(const UTacItemDefinition* Definition, int32 MaxUtility) const;

	FTacInventoryChangedSignature OnChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ATacCharacter* GetCharacter() const;
	uint16 ChooseSkin(const UTacWeaponDefinition* Definition) const;
	void SetActiveWeapon(ATacWeapon* Weapon);
	void SortWeapons();

	UFUNCTION(Server, Reliable)
	void ServerEquip(ATacWeapon* Weapon);

	UFUNCTION(Server, Reliable)
	void ServerDropActive();

	UFUNCTION()
	void OnRep_Weapons();

	UFUNCTION()
	void OnRep_ActiveWeapon(ATacWeapon* Previous);

	UFUNCTION()
	void OnRep_EquipOrder();

	UPROPERTY(ReplicatedUsing = OnRep_Weapons)
	TArray<TObjectPtr<ATacWeapon>> Weapons;

	/** Not sent to the owner, whose prediction would otherwise be overwritten by older values. */
	UPROPERTY(ReplicatedUsing = OnRep_ActiveWeapon)
	TObjectPtr<ATacWeapon> ActiveWeapon;

	UPROPERTY(ReplicatedUsing = OnRep_EquipOrder)
	FTacEquipOrder EquipOrder;

	UPROPERTY(Replicated)
	bool bPurgeKit = false;

	UPROPERTY(Transient)
	TObjectPtr<ATacWeapon> PreviousWeapon;

	uint8 HandledOrder = 0;
};
