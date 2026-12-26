#include "Objectives/TacObjectiveSite.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Components/BoxComponent.h"
#include "Core/TacTypes.h"
#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Objectives/TacBreachCore.h"
#include "Objectives/TacObjectiveRules.h"

ATacObjectiveSite::ATacObjectiveSite()
{
	PrimaryActorTick.bCanEverTick = false;

	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	Zone->InitBoxExtent(FVector(400., 400., 150.));
	Zone->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Zone->SetCollisionObjectType(ECC_WorldDynamic);
	Zone->SetCollisionResponseToAllChannels(ECR_Ignore);
	Zone->SetCollisionResponseToChannel(TacCollision::Interact, ECR_Overlap);
	Zone->SetCanEverAffectNavigation(false);
	Zone->ShapeColor = FColor(255, 150, 30);
	RootComponent = Zone;
}

bool ATacObjectiveSite::Contains(const FVector& Location) const
{
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = Zone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

FBox ATacObjectiveSite::GetBounds() const
{
	return Zone->Bounds.GetBox();
}

FVector ATacObjectiveSite::GetRandomPoint() const
{
	const FVector Extent = Zone->GetUnscaledBoxExtent();
	const FVector Local(FMath::FRandRange(-0.8, 0.8) * Extent.X, FMath::FRandRange(-0.8, 0.8) * Extent.Y, -Extent.Z * 0.5);
	return Zone->GetComponentTransform().TransformPosition(Local);
}

bool ATacObjectiveSite::CanInteract(const ATacCharacter& Character) const
{
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	return GameState && GameState->GetPhase() == ETacMatchPhase::Live
		&& Character.GetSide() == ETacSide::Attack
		&& Character.GetInventory()->FindInSlot(ETacEquipSlot::Device) != nullptr
		&& !Character.GetCharacterMovement()->IsFalling()
		&& Contains(Character.GetActorLocation());
}

float ATacObjectiveSite::GetInteractDuration(const ATacCharacter& Character) const
{
	return Character.GetMatchRules().SeatTime;
}

FText ATacObjectiveSite::GetInteractPrompt(const ATacCharacter& Character) const
{
	return FText::Format(NSLOCTEXT("Tac", "SeatCore", "Seat Breach Core at {0}"), DisplayName);
}

void ATacObjectiveSite::OnInteractCompleted(ATacCharacter& Character)
{
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	UTacBreachRules* Rules = GameMode ? Cast<UTacBreachRules>(GameMode->GetObjectiveRules()) : nullptr;
	if (!Rules)
	{
		return;
	}

	UTacInventoryComponent* Inventory = Character.GetInventory();
	Inventory->RemoveWeapon(Inventory->FindInSlot(ETacEquipSlot::Device));
	ATacBreachCore& Core = ATacBreachCore::SeatAt(Character, *this);
	Rules->NotifyCoreSeated(*GameMode, Character, *this, Core);
}

ATacObjectiveSite* ATacObjectiveSite::FindById(const UWorld* World, FName Id)
{
	for (TActorIterator<ATacObjectiveSite> It(World); It; ++It)
	{
		if (It->SiteId == Id)
		{
			return *It;
		}
	}
	return nullptr;
}
