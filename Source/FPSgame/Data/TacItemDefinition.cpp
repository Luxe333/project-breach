#include "Data/TacItemDefinition.h"

#include "Equipment/TacThrownProjectile.h"
#include "Weapons/TacWeapon.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "TacItems"

UTacFirearmDefinition::UTacFirearmDefinition()
{
	Slot = ETacEquipSlot::Primary;
}

UTacThrowableDefinition::UTacThrowableDefinition()
{
	Category = ETacItemCategory::Utility;
	Slot = ETacEquipSlot::Utility;
	Stance = ETacWeaponStance::Throwable;
	EquipTime = 0.45f;
	MoveSpeedScale = 1.f;
}

UTacDeviceDefinition::UTacDeviceDefinition()
{
	Category = ETacItemCategory::Equipment;
	Slot = ETacEquipSlot::Device;
	Stance = ETacWeaponStance::Device;
	EquipTime = 0.5f;
	MoveSpeedScale = 1.f;
}

UTacMeleeDefinition::UTacMeleeDefinition()
{
	Category = ETacItemCategory::Melee;
	Slot = ETacEquipSlot::Melee;
	Stance = ETacWeaponStance::Melee;
	EquipTime = 0.4f;
	MoveSpeedScale = 1.f;
	EliminationReward = 1200;
	Thrust.Damage = 58.f;
	Thrust.BackDamage = 165.f;
	Thrust.Range = 140.f;
	Thrust.WindUp = 0.24f;
	Thrust.Interval = 1.05f;
}

UTacGearDefinition::UTacGearDefinition()
{
	Category = ETacItemCategory::Armor;
	Slot = ETacEquipSlot::None;
}

uint8 UTacItemCatalog::IndexOf(const UTacItemDefinition* Item) const
{
	const int32 Index = Item ? Items.IndexOfByKey(Item) : INDEX_NONE;
	return Index == INDEX_NONE ? InvalidIndex : static_cast<uint8>(Index);
}

UTacItemDefinition* UTacItemCatalog::FindByTag(const FGameplayTag& Tag) const
{
	const TObjectPtr<UTacItemDefinition>* Found = Items.FindByPredicate(
		[&Tag](const TObjectPtr<UTacItemDefinition>& Item) { return Item && Item->ItemTag == Tag; });
	return Found ? *Found : nullptr;
}

UTacItemDefinition* UTacItemCatalog::FindByName(FName AssetName) const
{
	const TObjectPtr<UTacItemDefinition>* Found = Items.FindByPredicate(
		[AssetName](const TObjectPtr<UTacItemDefinition>& Item) { return Item && Item->GetFName() == AssetName; });
	return Found ? *Found : nullptr;
}

#if WITH_EDITOR
EDataValidationResult UTacFirearmDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	const auto Fail = [&Context, &Result](const FText& Message)
	{
		Context.AddError(Message);
		Result = EDataValidationResult::Invalid;
	};

	if (!WeaponClass)
	{
		Fail(LOCTEXT("NoWeaponClass", "Firearm has no weapon class."));
	}
	if (Recoil.Pattern.Num() < 2)
	{
		Fail(LOCTEXT("NoPattern", "Recoil pattern needs at least two entries."));
	}
	else if (!Recoil.Pattern[0].IsNearlyZero())
	{
		Fail(LOCTEXT("PatternStart", "The first recoil pattern entry must be zero: the first shot goes where the crosshair is."));
	}
	if (Scope.bHasScope && Scope.ZoomLevels.Num() == 0)
	{
		Fail(LOCTEXT("NoZoom", "Scoped firearm has no zoom levels."));
	}
	return Result;
}

EDataValidationResult UTacItemCatalog::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Items.Num() >= InvalidIndex)
	{
		Context.AddError(LOCTEXT("TooMany", "The catalog index is replicated as one byte; too many items."));
		Result = EDataValidationResult::Invalid;
	}
	if (Items.Contains(nullptr))
	{
		Context.AddError(LOCTEXT("NullItem", "Catalog contains an empty entry."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
