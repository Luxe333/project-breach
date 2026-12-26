#pragma once

#include "CoreMinimal.h"
#include "Character/TacInteraction.h"
#include "GameFramework/Actor.h"
#include "TacObjectiveSite.generated.h"

class UBoxComponent;

/** Facility where the Breach Core can be seated. */
UCLASS()
class FPSGAME_API ATacObjectiveSite : public AActor, public ITacInteractable
{
	GENERATED_BODY()

public:
	ATacObjectiveSite();

	/** Short identifier shown on markers and in call-outs, e.g. "C". */
	FName GetSiteId() const { return SiteId; }
	const FText& GetDisplayName() const { return DisplayName; }

	bool Contains(const FVector& Location) const;

	/** Random point on the floor of the site, for bots. */
	FVector GetRandomPoint() const;
	FBox GetBounds() const;

	//~ ITacInteractable: seating the Core
	virtual bool CanInteract(const ATacCharacter& Character) const override;
	virtual float GetInteractDuration(const ATacCharacter& Character) const override;
	virtual FText GetInteractPrompt(const ATacCharacter& Character) const override;
	virtual void OnInteractCompleted(ATacCharacter& Character) override;

	static ATacObjectiveSite* FindById(const UWorld* World, FName Id);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FName SiteId = TEXT("C");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Objective")
	FText DisplayName;

private:
	UPROPERTY(VisibleAnywhere, Category = "Objective")
	TObjectPtr<UBoxComponent> Zone;
};
