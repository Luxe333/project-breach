#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Core/TacTypes.h"
#include "TacHealthComponent.generated.h"

class AController;
class UTacItemDefinition;

/** Everything the server knows about one instance of damage. Never sent by a client. */
USTRUCT(BlueprintType)
struct FTacDamageInfo
{
	GENERATED_BODY()

	/** Damage after range, region and penetration, before armour. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	float Damage = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	float ArmorPenetration = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	ETacHitRegion Region = ETacHitRegion::None;

	/** May be null for environmental damage. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TObjectPtr<AController> Instigator;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	TObjectPtr<const UTacItemDefinition> Source;

	/** World position the damage came from, for the directional indicator. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	FVector Origin = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bThroughWall = false;

	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bThroughSmoke = false;

	/** Skips friendly-fire scaling, e.g. for the Breach Core and for falling. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage")
	bool bEnvironmental = false;
};

/** Result of applying damage, for hit confirmation and statistics. */
struct FTacDamageResult
{
	float HealthLost = 0.f;
	float ArmorLost = 0.f;
	bool bKilled = false;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FTacDamagedSignature, const FTacDamageInfo&, const FTacDamageResult&);
DECLARE_MULTICAST_DELEGATE(FTacVitalsChangedSignature);

/**
 * Health and armour. Only the server changes them.
 *
 * Exact values replicate to the owner alone. Team-mates receive them through UTacTeamViewComponent, and enemies never
 * receive them, so a modified client cannot display opponents' health.
 */
UCLASS(ClassGroup = (Tactical), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UTacHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	static constexpr float MaxHealth = 100.f;
	static constexpr float MaxArmor = 100.f;

	UTacHealthComponent();

	/** Authority only. */
	FTacDamageResult ApplyDamage(const FTacDamageInfo& Info);

	/** Authority only. */
	void GiveArmor(bool bWithHelmet);
	void SetVitals(float InHealth, float InArmor, bool bInHelmet);

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetArmor() const { return Armor; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool HasHelmet() const { return bHelmet; }

	UFUNCTION(BlueprintPure, Category = "Health")
	bool IsAlive() const { return Health > 0.f; }

	/** Damage dealt to this character per attacker, for assists and the round summary. Authority only. */
	const TMap<TWeakObjectPtr<AController>, float>& GetDamageLog() const { return DamageLog; }

	/** Authority only. */
	FTacDamagedSignature OnDamaged;

	/** Server and owning client. */
	FTacVitalsChangedSignature OnVitalsChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_Vitals();

	UPROPERTY(ReplicatedUsing = OnRep_Vitals)
	float Health = MaxHealth;

	UPROPERTY(ReplicatedUsing = OnRep_Vitals)
	float Armor = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Vitals)
	bool bHelmet = false;

	TMap<TWeakObjectPtr<AController>, float> DamageLog;
};
