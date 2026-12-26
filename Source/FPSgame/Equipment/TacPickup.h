#pragma once

#include "CoreMinimal.h"
#include "Character/TacInteraction.h"
#include "GameFramework/Actor.h"
#include "TacPickup.generated.h"

class ATacWeapon;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;
class UTacWeaponDefinition;

/** A weapon or utility item lying on the ground. Keeps its ammunition. */
UCLASS()
class FPSGAME_API ATacPickup : public AActor, public ITacInteractable
{
	GENERATED_BODY()

public:
	ATacPickup();

	/** Authority only. */
	static ATacPickup* SpawnFromWeapon(ATacCharacter& Dropper, const ATacWeapon& Weapon, const FVector& Location, const FVector& Impulse);

	const UTacWeaponDefinition* GetDefinition() const { return Definition; }

	//~ ITacInteractable
	virtual bool CanInteract(const ATacCharacter& Character) const override;
	virtual FText GetInteractPrompt(const ATacCharacter& Character) const override;
	virtual void OnInteractCompleted(ATacCharacter& Character) override;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION()
	void OnRep_Definition();

	UFUNCTION()
	void OnTouched(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void GiveTo(ATacCharacter& Character);

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<USphereComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<UStaticMeshComponent> MagazineMesh;

	UPROPERTY(VisibleAnywhere, Category = "Pickup")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	TObjectPtr<const UTacWeaponDefinition> Definition;

	/** Finish of the dropped weapon. It stays with the weapon, whoever picks it up. */
	UPROPERTY(ReplicatedUsing = OnRep_Definition)
	uint16 Skin = 0xFFFF;

	//~ Authority only
	int32 Magazine = 0;
	int32 Reserve = 0;
	int32 Count = 1;
	TWeakObjectPtr<ATacCharacter> DroppedBy;
	double DropTime = 0.0;
};
