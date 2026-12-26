#include "Equipment/TacPickup.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "Equipment/TacThrowable.h"
#include "Equipment/TacTossMovement.h"
#include "Net/UnrealNetwork.h"
#include "Weapons/TacFirearm.h"

namespace
{
	/** The dropper must step away (or wait) before the item sticks to them again. */
	constexpr double RepickDelay = 1.2;
}

ATacPickup::ATacPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetReplicatingMovement(true);
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(20.f);
	SetMinNetUpdateFrequency(2.f);

	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	Body->InitSphereRadius(9.f);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(TacCollision::Projectile);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
	Body->SetCollisionResponseToChannel(TacCollision::Interact, ECR_Overlap);
	Body->SetCanEverAffectNavigation(false);
	RootComponent = Body;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Body);
	Trigger->InitSphereRadius(62.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(TacCollision::Projectile);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetCanEverAffectNavigation(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetRelativeLocationAndRotation(FVector(0., 0., -6.), FRotator(0., 0., 90.));
	Mesh->SetCanEverAffectNavigation(false);

	MagazineMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Magazine"));
	MagazineMesh->SetupAttachment(Mesh);
	MagazineMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MagazineMesh->SetCanEverAffectNavigation(false);

	Movement = CreateDefaultSubobject<UTacTossMovement>(TEXT("Movement"));
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.22f;
	Movement->Friction = 0.65f;
	Movement->BounceVelocityStopSimulatingThreshold = 45.f;
	Movement->ProjectileGravityScale = 1.1f;
	Movement->bRotationFollowsVelocity = false;
}

void ATacPickup::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacPickup, Definition, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATacPickup, Skin, COND_InitialOnly);
}

ATacPickup* ATacPickup::SpawnFromWeapon(ATacCharacter& Dropper, const ATacWeapon& Weapon, const FVector& Location, const FVector& Impulse)
{
	const FTransform Transform(FRotator(0., Dropper.GetActorRotation().Yaw + FMath::FRandRange(-30.f, 30.f), 0.), Location);
	ATacPickup* Pickup = Dropper.GetWorld()->SpawnActorDeferred<ATacPickup>(StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Pickup->Definition = Weapon.GetDefinition();
	Pickup->Skin = Weapon.GetSkinIndex();
	Pickup->DroppedBy = &Dropper;
	Pickup->DropTime = Dropper.GetWorld()->GetTimeSeconds();
	if (const ATacFirearm* Firearm = Cast<ATacFirearm>(&Weapon))
	{
		Pickup->Magazine = Firearm->GetMagazineAmmo();
		Pickup->Reserve = Firearm->GetReserveAmmo();
	}
	if (const ATacThrowable* Throwable = Cast<ATacThrowable>(&Weapon))
	{
		Pickup->Count = Throwable->GetCount();
	}
	Pickup->Movement->Velocity = Impulse;
	Pickup->FinishSpawning(Transform);
	return Pickup;
}

void ATacPickup::BeginPlay()
{
	Super::BeginPlay();
	OnRep_Definition();
	if (HasAuthority())
	{
		Trigger->OnComponentBeginOverlap.AddDynamic(this, &ATacPickup::OnTouched);
	}
	else
	{
		// Clients follow replicated movement only.
		Movement->Deactivate();
	}
}

void ATacPickup::OnRep_Definition()
{
	if (Definition)
	{
		Mesh->SetStaticMesh(Definition->Presentation.BodyMesh);
		MagazineMesh->SetStaticMesh(Definition->Presentation.MagazineMesh);
		const UTacSkinDefinition* Finish = UTacContent::Get().GetCosmetics().GetSkin(Skin);
		TacCosmetics::ApplySkin(Finish && Finish->Weapon == Definition ? Finish : nullptr, { Mesh.Get(), MagazineMesh.Get() });
	}
}

bool ATacPickup::CanInteract(const ATacCharacter& Character) const
{
	return Definition && !IsActorBeingDestroyed() && Character.IsAlive()
		&& Character.GetInventory()->CanCarry(Definition, Character.GetMatchRules().Economy.MaxUtility);
}

FText ATacPickup::GetInteractPrompt(const ATacCharacter& Character) const
{
	return FText::Format(NSLOCTEXT("Tac", "TakeItem", "Take {0}"), Definition ? Definition->DisplayName : FText::GetEmpty());
}

void ATacPickup::OnInteractCompleted(ATacCharacter& Character)
{
	GiveTo(Character);
}

void ATacPickup::OnTouched(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	ATacCharacter* Character = Cast<ATacCharacter>(OtherActor);
	if (!Character || !CanInteract(*Character))
	{
		return;
	}
	if (Character == DroppedBy && GetWorld()->GetTimeSeconds() - DropTime < RepickDelay)
	{
		return;
	}
	// Walking over something only fills an empty slot, it never swaps the player's weapon.
	if (Definition->Slot == ETacEquipSlot::Utility || !Character->GetInventory()->FindInSlot(Definition->Slot))
	{
		GiveTo(*Character);
	}
}

void ATacPickup::GiveTo(ATacCharacter& Character)
{
	UTacInventoryComponent* Inventory = Character.GetInventory();
	ATacWeapon* Weapon = Inventory->GiveWeapon(Definition, Count, true, Skin);
	if (!Weapon)
	{
		return;
	}
	if (ATacFirearm* Firearm = Cast<ATacFirearm>(Weapon))
	{
		Firearm->SetAmmo(Magazine, Reserve);
	}
	if (Definition->Slot == ETacEquipSlot::Primary)
	{
		Inventory->EquipBest();
	}
	Destroy();
}
