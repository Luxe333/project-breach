#include "Character/TacHealthComponent.h"

#include "GameFramework/Controller.h"
#include "Net/UnrealNetwork.h"
#include "Weapons/TacGunMath.h"

UTacHealthComponent::UTacHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTacHealthComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTacHealthComponent, Health, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTacHealthComponent, Armor, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UTacHealthComponent, bHelmet, COND_OwnerOnly);
}

FTacDamageResult UTacHealthComponent::ApplyDamage(const FTacDamageInfo& Info)
{
	FTacDamageResult Result;
	if (!ensure(GetOwner()->HasAuthority()) || !IsAlive() || Info.Damage <= 0.f || !FMath::IsFinite(Info.Damage))
	{
		return Result;
	}

	float HealthDamage = Info.Damage;
	if (TacGunMath::IsRegionArmored(Info.Region, Armor > 0.f, bHelmet && Armor > 0.f))
	{
		const TacGunMath::FArmorResult Split = TacGunMath::ResolveArmor(Info.Damage, Info.ArmorPenetration, Armor);
		HealthDamage = Split.HealthDamage;
		Result.ArmorLost = Split.ArmorDamage;
	}

	// Whole points only: what the HUD shows is exactly what the simulation uses.
	HealthDamage = FMath::Max(1.f, FMath::FloorToFloat(HealthDamage));
	Result.ArmorLost = FMath::Min(Armor, FMath::CeilToFloat(Result.ArmorLost));
	Result.HealthLost = FMath::Min(Health, HealthDamage);

	Armor -= Result.ArmorLost;
	Health -= Result.HealthLost;
	if (Armor <= 0.f)
	{
		bHelmet = false;
	}
	Result.bKilled = Health <= 0.f;

	if (Info.Instigator)
	{
		DamageLog.FindOrAdd(Info.Instigator.Get()) += Result.HealthLost;
	}

	OnVitalsChanged.Broadcast();
	OnDamaged.Broadcast(Info, Result);
	return Result;
}

void UTacHealthComponent::GiveArmor(bool bWithHelmet)
{
	Armor = MaxArmor;
	bHelmet |= bWithHelmet;
	OnVitalsChanged.Broadcast();
}

void UTacHealthComponent::SetVitals(float InHealth, float InArmor, bool bInHelmet)
{
	Health = FMath::Clamp(InHealth, 0.f, MaxHealth);
	Armor = FMath::Clamp(InArmor, 0.f, MaxArmor);
	bHelmet = bInHelmet && Armor > 0.f;
	DamageLog.Reset();
	OnVitalsChanged.Broadcast();
}

void UTacHealthComponent::OnRep_Vitals()
{
	OnVitalsChanged.Broadcast();
}
