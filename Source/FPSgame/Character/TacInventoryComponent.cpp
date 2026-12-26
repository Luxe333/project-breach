#include "Character/TacInventoryComponent.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "Match/TacPlayerState.h"
#include "Equipment/TacPickup.h"
#include "Equipment/TacThrowable.h"
#include "Net/UnrealNetwork.h"
#include "Objectives/TacBreachCore.h"
#include "Weapons/TacFirearm.h"
#include "Weapons/TacWeapon.h"

UTacInventoryComponent::UTacInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTacInventoryComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTacInventoryComponent, Weapons, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTacInventoryComponent, ActiveWeapon, COND_SkipOwner);
	DOREPLIFETIME_CONDITION(UTacInventoryComponent, EquipOrder, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTacInventoryComponent, bPurgeKit, COND_OwnerOnly);
}

void UTacInventoryComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// A body replaced at the start of a round takes its weapons along. They are separate actors and would otherwise
	// stay behind, invisible but still replicated.
	if (EndPlayReason == EEndPlayReason::Destroyed && GetOwner() && GetOwner()->HasAuthority())
	{
		DestroyAll();
	}
	Super::EndPlay(EndPlayReason);
}

ATacCharacter* UTacInventoryComponent::GetCharacter() const
{
	return Cast<ATacCharacter>(GetOwner());
}

// ---------------------------------------------------------------------------------------------------------------------
// Contents (authority)
// ---------------------------------------------------------------------------------------------------------------------

bool UTacInventoryComponent::CanCarry(const UTacItemDefinition* Definition, int32 MaxUtility) const
{
	if (!Definition)
	{
		return false;
	}
	if (const UTacGearDefinition* Gear = Cast<UTacGearDefinition>(Definition))
	{
		const UTacHealthComponent* Health = GetCharacter()->GetHealth();
		switch (Gear->GearType)
		{
		case ETacGearType::Vest:			return Health->GetArmor() < UTacHealthComponent::MaxArmor;
		case ETacGearType::VestAndHelmet:	return Health->GetArmor() < UTacHealthComponent::MaxArmor || !Health->HasHelmet();
		case ETacGearType::PurgeKit:		return !bPurgeKit;
		}
		return false;
	}
	if (Definition->Slot == ETacEquipSlot::Utility)
	{
		const ATacThrowable* Existing = Cast<ATacThrowable>(FindByDefinition(Definition));
		return GetUtilityCount() < MaxUtility && (!Existing || Existing->GetCount() < Definition->MaxCarried);
	}
	const ATacWeapon* Occupant = FindInSlot(Definition->Slot);
	return !Occupant || Occupant->GetDefinition() != Definition;
}

uint16 UTacInventoryComponent::ChooseSkin(const UTacWeaponDefinition* Definition) const
{
	const ATacCharacter* Character = GetCharacter();
	const ATacPlayerState* Player = Character ? Character->GetPlayerState<ATacPlayerState>() : nullptr;
	return Player ? Player->GetSkinFor(Definition) : ATacWeapon::NoSkin;
}

void UTacInventoryComponent::RefreshSkins()
{
	for (ATacWeapon* Weapon : Weapons)
	{
		if (IsValid(Weapon) && !Weapon->IsSkinLocked())
		{
			Weapon->SetSkin(ChooseSkin(Weapon->GetDefinition()), false);
		}
	}
}

ATacWeapon* UTacInventoryComponent::GiveWeapon(const UTacWeaponDefinition* Definition, int32 Count, bool bDropReplaced, int32 SkinOverride)
{
	ATacCharacter* Character = GetCharacter();
	if (!ensure(Character && Character->HasAuthority()) || !Definition || !Definition->WeaponClass)
	{
		return nullptr;
	}

	if (Definition->Slot == ETacEquipSlot::Utility)
	{
		if (ATacThrowable* Existing = Cast<ATacThrowable>(FindByDefinition(Definition)))
		{
			Existing->AddCount(Count);
			OnChanged.Broadcast();
			return Existing;
		}
	}
	else if (ATacWeapon* Occupant = FindInSlot(Definition->Slot))
	{
		if (!bDropReplaced || !DropWeapon(Occupant, Character->GetActorForwardVector() * 150.f))
		{
			RemoveWeapon(Occupant);
		}
	}

	const FTransform SpawnTransform(Character->GetActorLocation());
	ATacWeapon* Weapon = GetWorld()->SpawnActorDeferred<ATacWeapon>(Definition->WeaponClass, SpawnTransform, Character, Character,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	const bool bKeepSkin = SkinOverride >= 0;
	Weapon->InitializeWeapon(Definition, bKeepSkin ? static_cast<uint16>(SkinOverride) : ChooseSkin(Definition), bKeepSkin);
	if (ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon))
	{
		Throwable->AddCount(Count);
	}
	Weapon->FinishSpawning(SpawnTransform);

	Weapons.Add(Weapon);
	SortWeapons();
	OnChanged.Broadcast();
	return Weapon;
}

void UTacInventoryComponent::SortWeapons()
{
	Weapons.RemoveAll([](const TObjectPtr<ATacWeapon>& Weapon) { return !IsValid(Weapon); });
	Weapons.StableSort([](const ATacWeapon& A, const ATacWeapon& B)
	{
		return A.GetDefinition() && B.GetDefinition() && A.GetDefinition()->Slot < B.GetDefinition()->Slot;
	});
}

void UTacInventoryComponent::RemoveWeapon(ATacWeapon* Weapon)
{
	if (!Weapon)
	{
		return;
	}
	const bool bWasActive = ActiveWeapon == Weapon;
	if (bWasActive)
	{
		Weapon->OnUnequipped();
		ActiveWeapon = nullptr;
	}
	if (PreviousWeapon == Weapon)
	{
		PreviousWeapon = nullptr;
	}
	Weapons.Remove(Weapon);
	Weapon->Destroy();

	if (bWasActive && GetCharacter()->IsAlive())
	{
		EquipBest();
	}
	OnChanged.Broadcast();
}

bool UTacInventoryComponent::DropWeapon(ATacWeapon* Weapon, const FVector& Impulse)
{
	ATacCharacter* Character = GetCharacter();
	if (!Weapon || !Weapon->CanBeDropped() || !Weapons.Contains(Weapon))
	{
		return false;
	}

	const FVector Location = Character->GetPawnViewLocation() + Character->GetActorForwardVector() * 35.f - FVector(0., 0., 25.);
	if (Weapon->GetDefinition()->Slot == ETacEquipSlot::Device)
	{
		ATacBreachCore::DropFrom(*Character, Location, Impulse);
	}
	else
	{
		ATacPickup::SpawnFromWeapon(*Character, *Weapon, Location, Impulse);
	}
	RemoveWeapon(Weapon);
	return true;
}

void UTacInventoryComponent::DropEverything()
{
	ATacWeapon* Firearm = FindInSlot(ETacEquipSlot::Primary);
	if (!Firearm)
	{
		Firearm = FindInSlot(ETacEquipSlot::Sidearm);
	}
	const auto Scatter = [] { return FVector(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 160.f); };
	DropWeapon(Firearm, Scatter());
	DropWeapon(FindInSlot(ETacEquipSlot::Utility), Scatter());
	DropWeapon(FindInSlot(ETacEquipSlot::Device), Scatter());
	bPurgeKit = false;
	DestroyAll();
}

void UTacInventoryComponent::DestroyAll()
{
	for (ATacWeapon* Weapon : TArray<TObjectPtr<ATacWeapon>>(Weapons))
	{
		if (IsValid(Weapon))
		{
			Weapon->Destroy();
		}
	}
	Weapons.Reset();
	ActiveWeapon = nullptr;
	PreviousWeapon = nullptr;
	OnChanged.Broadcast();
}

void UTacInventoryComponent::SetPurgeKit(bool bInHasKit)
{
	bPurgeKit = bInHasKit;
	OnChanged.Broadcast();
}

FTacLoadout UTacInventoryComponent::CaptureLoadout() const
{
	FTacLoadout Loadout;
	for (const ATacWeapon* Weapon : Weapons)
	{
		// The Core is objective state and the knife standard issue: both are handed out again every round.
		const ETacEquipSlot Slot = IsValid(Weapon) && Weapon->GetDefinition() ? Weapon->GetDefinition()->Slot : ETacEquipSlot::None;
		if (Slot != ETacEquipSlot::None && Slot != ETacEquipSlot::Device && Slot != ETacEquipSlot::Melee)
		{
			FTacLoadoutItem& Item = Loadout.Items.AddDefaulted_GetRef();
			Item.Definition = Weapon->GetDefinition();
			Item.Skin = Weapon->GetSkinIndex();
			Item.bSkinLocked = Weapon->IsSkinLocked();
			const ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
			Item.Count = Throwable ? Throwable->GetCount() : 1;
		}
	}
	const UTacHealthComponent* Health = GetCharacter()->GetHealth();
	Loadout.Armor = Health->GetArmor();
	Loadout.bHelmet = Health->HasHelmet();
	Loadout.bPurgeKit = bPurgeKit;
	return Loadout;
}

void UTacInventoryComponent::ApplyLoadout(const FTacLoadout& Loadout)
{
	for (const FTacLoadoutItem& Item : Loadout.Items)
	{
		GiveWeapon(Item.Definition, Item.Count, false, Item.bSkinLocked ? static_cast<int32>(Item.Skin) : -1);
	}
	GetCharacter()->GetHealth()->SetVitals(UTacHealthComponent::MaxHealth, Loadout.Armor, Loadout.bHelmet);
	SetPurgeKit(Loadout.bPurgeKit);
}

void UTacInventoryComponent::EquipBest()
{
	for (const ETacEquipSlot Slot : { ETacEquipSlot::Primary, ETacEquipSlot::Sidearm, ETacEquipSlot::Melee, ETacEquipSlot::Utility, ETacEquipSlot::Device })
	{
		if (ATacWeapon* Weapon = FindInSlot(Slot))
		{
			SetActiveWeapon(Weapon);
			EquipOrder.Weapon = Weapon;
			++EquipOrder.Serial;
			return;
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Selection
// ---------------------------------------------------------------------------------------------------------------------

void UTacInventoryComponent::SetActiveWeapon(ATacWeapon* Weapon)
{
	if (ActiveWeapon == Weapon)
	{
		return;
	}
	if (IsValid(ActiveWeapon))
	{
		ActiveWeapon->OnUnequipped();
		PreviousWeapon = ActiveWeapon;
	}
	ActiveWeapon = Weapon;
	if (ActiveWeapon)
	{
		ActiveWeapon->OnEquipped();
	}
	GetCharacter()->NotifyWeaponChanged();
	OnChanged.Broadcast();
}

void UTacInventoryComponent::EquipWeapon(ATacWeapon* Weapon)
{
	const ATacCharacter* Character = GetCharacter();
	if (!IsValid(Weapon) || Weapon == ActiveWeapon || !Weapons.Contains(Weapon) || !Character->IsAlive() || Character->IsInteracting())
	{
		return;
	}
	SetActiveWeapon(Weapon);
	if (!Character->HasAuthority())
	{
		ServerEquip(Weapon);
	}
}

void UTacInventoryComponent::ServerEquip_Implementation(ATacWeapon* Weapon)
{
	if (IsValid(Weapon) && Weapons.Contains(Weapon) && GetCharacter()->IsAlive())
	{
		SetActiveWeapon(Weapon);
	}
	else
	{
		// The weapon was lost in the meantime. Tell the client what it is really holding.
		EquipOrder.Weapon = ActiveWeapon;
		++EquipOrder.Serial;
	}
}

void UTacInventoryComponent::EquipSlot(ETacEquipSlot Slot)
{
	if (Slot != ETacEquipSlot::Utility)
	{
		EquipWeapon(FindInSlot(Slot));
		return;
	}

	// Repeated presses step through the carried utility.
	TArray<ATacWeapon*> Utility;
	for (ATacWeapon* Weapon : Weapons)
	{
		if (IsValid(Weapon) && Weapon->GetDefinition() && Weapon->GetDefinition()->Slot == ETacEquipSlot::Utility)
		{
			Utility.Add(Weapon);
		}
	}
	if (Utility.Num() > 0)
	{
		EquipWeapon(Utility[(Utility.IndexOfByKey(ActiveWeapon.Get()) + 1) % Utility.Num()]);
	}
}

void UTacInventoryComponent::CycleWeapon(int32 Direction)
{
	const int32 Count = Weapons.Num();
	const int32 Current = Weapons.IndexOfByKey(ActiveWeapon);
	if (Count > 1 && Current != INDEX_NONE)
	{
		EquipWeapon(Weapons[(Current + Direction + Count) % Count]);
	}
}

void UTacInventoryComponent::EquipLast()
{
	if (IsValid(PreviousWeapon))
	{
		EquipWeapon(PreviousWeapon);
	}
}

void UTacInventoryComponent::RequestDrop()
{
	if (GetCharacter()->HasAuthority())
	{
		ServerDropActive_Implementation();
	}
	else
	{
		ServerDropActive();
	}
}

void UTacInventoryComponent::ServerDropActive_Implementation()
{
	const ATacCharacter* Character = GetCharacter();
	if (Character->IsAlive() && !Character->IsInteracting())
	{
		DropWeapon(ActiveWeapon, Character->GetBaseAimRotation().Vector() * 420.f + FVector(0., 0., 120.));
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Queries and replication
// ---------------------------------------------------------------------------------------------------------------------

ATacWeapon* UTacInventoryComponent::FindInSlot(ETacEquipSlot Slot) const
{
	const TObjectPtr<ATacWeapon>* Found = Weapons.FindByPredicate([Slot](const TObjectPtr<ATacWeapon>& Weapon)
	{
		return IsValid(Weapon) && Weapon->GetDefinition() && Weapon->GetDefinition()->Slot == Slot;
	});
	return Found ? *Found : nullptr;
}

ATacWeapon* UTacInventoryComponent::FindByDefinition(const UTacItemDefinition* Definition) const
{
	const TObjectPtr<ATacWeapon>* Found = Weapons.FindByPredicate([Definition](const TObjectPtr<ATacWeapon>& Weapon)
	{
		return IsValid(Weapon) && Weapon->GetDefinition() == Definition;
	});
	return Found ? *Found : nullptr;
}

int32 UTacInventoryComponent::GetUtilityCount() const
{
	int32 Total = 0;
	for (const ATacWeapon* Weapon : Weapons)
	{
		const ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
		Total += Throwable ? Throwable->GetCount() : 0;
	}
	return Total;
}

void UTacInventoryComponent::OnRep_Weapons()
{
	// The predicted weapon may have been taken away (dropped, thrown, destroyed).
	if (ActiveWeapon && !Weapons.Contains(ActiveWeapon))
	{
		ActiveWeapon = nullptr;
	}
	OnRep_EquipOrder();
	OnChanged.Broadcast();
}

void UTacInventoryComponent::OnRep_ActiveWeapon(ATacWeapon* Previous)
{
	if (IsValid(Previous) && Previous != ActiveWeapon)
	{
		Previous->OnUnequipped();
	}
	if (IsValid(ActiveWeapon))
	{
		ActiveWeapon->OnEquipped();
	}
	if (ATacCharacter* Character = GetCharacter())
	{
		Character->NotifyWeaponChanged();
	}
	OnChanged.Broadcast();
}

void UTacInventoryComponent::OnRep_EquipOrder()
{
	// Runs again once the weapon actor itself has arrived, so an order is never lost to replication order.
	if (EquipOrder.Serial != HandledOrder && IsValid(EquipOrder.Weapon) && EquipOrder.Weapon->GetDefinition() && Weapons.Contains(EquipOrder.Weapon))
	{
		HandledOrder = EquipOrder.Serial;
		SetActiveWeapon(EquipOrder.Weapon);
	}
}
