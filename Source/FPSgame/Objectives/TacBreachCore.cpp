#include "Objectives/TacBreachCore.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Core/TacGameplayTags.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FX/TacEffectsSubsystem.h"
#include "Equipment/TacTossMovement.h"
#include "Kismet/GameplayStatics.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Net/UnrealNetwork.h"
#include "Objectives/TacObjectiveRules.h"
#include "Objectives/TacObjectiveSite.h"

namespace
{
	constexpr double CoreRepickDelay = 1.2;
	constexpr double PurgeReach = 150.0;

	const FLinearColor DroppedColor(1.f, 0.55f, 0.1f);
	const FLinearColor SeatedColor(1.f, 0.12f, 0.05f);
	const FLinearColor PurgedColor(0.1f, 0.9f, 0.75f);
}

// ---------------------------------------------------------------------------------------------------------------------
// Carried
// ---------------------------------------------------------------------------------------------------------------------

void ATacCoreTool::StartFire()
{
	if (ATacCharacter* Character = GetCharacter())
	{
		Character->GetInteraction()->BeginInteract();
	}
}

void ATacCoreTool::StopFire()
{
	if (ATacCharacter* Character = GetCharacter())
	{
		Character->GetInteraction()->EndInteract();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// In the world
// ---------------------------------------------------------------------------------------------------------------------

ATacBreachCore::ATacBreachCore()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicatingMovement(true);
	SetNetUpdateFrequency(20.f);
	SetMinNetUpdateFrequency(5.f);

	Body = CreateDefaultSubobject<USphereComponent>(TEXT("Body"));
	Body->InitSphereRadius(14.f);
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(TacCollision::Projectile);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Body->SetCollisionResponseToChannel(TacCollision::Interact, ECR_Overlap);
	Body->SetCanEverAffectNavigation(false);
	RootComponent = Body;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Body);
	Trigger->InitSphereRadius(70.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionObjectType(TacCollision::Projectile);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetCanEverAffectNavigation(false);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Body);
	Mesh->SetRelativeLocation(FVector(0., 0., -13.));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCanEverAffectNavigation(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Body);
	Light->SetRelativeLocation(FVector(0., 0., 28.));
	Light->SetAttenuationRadius(320.f);
	Light->SetIntensity(0.f);
	Light->SetCastShadows(false);

	Movement = CreateDefaultSubobject<UTacTossMovement>(TEXT("Movement"));
	Movement->bShouldBounce = true;
	Movement->Bounciness = 0.15f;
	Movement->Friction = 0.8f;
	Movement->BounceVelocityStopSimulatingThreshold = 50.f;
	Movement->bRotationFollowsVelocity = false;
}

void ATacBreachCore::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacBreachCore, State);
	DOREPLIFETIME(ATacBreachCore, DetonationTime);
	DOREPLIFETIME(ATacBreachCore, BreachDuration);
	DOREPLIFETIME(ATacBreachCore, Purger);
}

double ATacBreachCore::GetServerNow() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

ATacBreachCore& ATacBreachCore::SpawnCore(UWorld& World, const FVector& Location, float Yaw, ETacCoreState InitialState)
{
	const FTransform Transform(FRotator(0., Yaw, 0.), Location);
	ATacBreachCore* Core = World.SpawnActorDeferred<ATacBreachCore>(StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Core->State = InitialState;
	return *Core;
}

ATacBreachCore& ATacBreachCore::DropFrom(ATacCharacter& Character, const FVector& Location, const FVector& Impulse)
{
	UWorld& World = *Character.GetWorld();
	const float Yaw = static_cast<float>(Character.GetActorRotation().Yaw);
	ATacBreachCore& Core = SpawnCore(World, Location, Yaw, ETacCoreState::Dropped);
	Core.DroppedBy = &Character;
	Core.DropTime = World.GetTimeSeconds();
	Core.Movement->Velocity = Impulse;
	Core.FinishSpawning(FTransform(FRotator(0., Yaw, 0.), Location));

	if (ATacGameMode* GameMode = World.GetAuthGameMode<ATacGameMode>())
	{
		GameMode->AnnounceToSide(ETacSide::Attack, TacTags::Announce_CoreDropped);
	}
	return Core;
}

ATacBreachCore& ATacBreachCore::SeatAt(ATacCharacter& Character, const ATacObjectiveSite& Site)
{
	UWorld& World = *Character.GetWorld();

	// Directly in front of the attacker, on the floor.
	const FVector Wanted = Character.GetActorLocation() + Character.GetActorForwardVector() * 45.0;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacSeat), false, &Character);
	const FCollisionObjectQueryParams StaticWorld(ECC_WorldStatic);
	FHitResult Hit;
	FVector Above = Character.GetActorLocation();
	if (!World.LineTraceSingleByObjectType(Hit, Above, Wanted, StaticWorld, Params))
	{
		Above = Wanted;
	}
	FVector Location = Above - FVector(0., 0., Character.GetSimpleCollisionHalfHeight() - 14.);
	if (World.LineTraceSingleByObjectType(Hit, Above, Above - FVector(0., 0., 250.), StaticWorld, Params))
	{
		Location = Hit.ImpactPoint + FVector(0., 0., 14.);
	}

	const float Yaw = static_cast<float>(Character.GetActorRotation().Yaw);
	ATacBreachCore& Core = SpawnCore(World, Location, Yaw, ETacCoreState::Seated);
	Core.BreachDuration = Character.GetMatchRules().BreachTime;
	Core.DetonationTime = static_cast<float>(World.GetTimeSeconds()) + Core.BreachDuration;
	Core.FinishSpawning(FTransform(FRotator(0., Yaw, 0.), Location));
	return Core;
}

void ATacBreachCore::BeginPlay()
{
	Super::BeginPlay();
	Mesh->SetStaticMesh(UTacContent::Get().GetPresentation().CoreMesh);
	if (HasAuthority())
	{
		Trigger->OnComponentBeginOverlap.AddDynamic(this, &ATacBreachCore::OnTouched);
	}
	if (!HasAuthority() || State != ETacCoreState::Dropped)
	{
		Movement->Deactivate();
	}
	OnRep_State();
}

void ATacBreachCore::OnRep_State()
{
	const FLinearColor Color = State == ETacCoreState::Seated ? SeatedColor : (State == ETacCoreState::Purged ? PurgedColor : DroppedColor);
	Light->SetLightColor(Color);
	Light->SetIntensity(State == ETacCoreState::Detonated ? 0.f : 2500.f);
}

float ATacBreachCore::GetBeepInterval(float RemainingTime, float TotalTime)
{
	const float Alpha = FMath::Clamp(RemainingTime / FMath::Max(TotalTime, 1.f), 0.f, 1.f);
	return FMath::Lerp(0.13f, 1.25f, FMath::Pow(Alpha, 0.8f));
}

void ATacBreachCore::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const double Now = GetServerNow();

	if (HasAuthority() && State == ETacCoreState::Seated && Now >= DetonationTime)
	{
		Detonate();
		return;
	}
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}

	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	if (State == ETacCoreState::Seated)
	{
		const float Remaining = FMath::Max(0.f, DetonationTime - static_cast<float>(Now));
		if (Now >= NextBeepTime && Remaining > 0.f)
		{
			NextBeepTime = Now + GetBeepInterval(Remaining, BreachDuration);
			if (UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>())
			{
				const float Pitch = FMath::GetMappedRangeValueClamped(FVector2f(BreachDuration, 0.f), FVector2f(0.95f, 1.35f), Remaining);
				Effects->PlaySound(Presentation.CoreBeep, GetActorLocation(), Presentation.ObjectiveAttenuation, 1.f, Pitch);
			}
		}
		// The light flashes with the beep and decays until the next one.
		const float SinceBeep = static_cast<float>(Now - (NextBeepTime - GetBeepInterval(Remaining, BreachDuration)));
		Light->SetIntensity(6000.f * FMath::Exp(-7.f * FMath::Max(0.f, SinceBeep)) + 350.f);
	}

	// Purging is audible to everybody nearby, which is what makes faking it worthwhile.
	const bool bPurging = State == ETacCoreState::Seated && IsValid(Purger);
	if (bPurging && !PurgeAudio && Presentation.CoreInteractLoop)
	{
		PurgeAudio = UGameplayStatics::SpawnSoundAttached(Presentation.CoreInteractLoop, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, Presentation.ObjectiveAttenuation);
	}
	else if (!bPurging && PurgeAudio)
	{
		PurgeAudio->FadeOut(0.1f, 0.f);
		PurgeAudio = nullptr;
	}
}

void ATacBreachCore::Detonate()
{
	State = ETacCoreState::Detonated;
	OnRep_State();
	if (Purger)
	{
		Purger->GetInteraction()->CancelInteraction();
	}

	// Decide the round before dealing damage: defenders caught in the blast do not change who won.
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	if (UTacBreachRules* Rules = GameMode ? Cast<UTacBreachRules>(GameMode->GetObjectiveRules()) : nullptr)
	{
		Rules->NotifyBreachCompleted(*GameMode);
	}

	const UTacMatchRules& MatchRules = GameMode ? GameMode->GetRules() : UTacContent::Get().GetDefaultRules();
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		ATacCharacter* Character = *It;
		const double Distance = FVector::Dist(GetActorLocation(), Character->GetActorLocation());
		if (!Character->IsAlive() || Distance >= MatchRules.BreachBlastRadius)
		{
			continue;
		}
		const float Falloff = FMath::Square(1.f - static_cast<float>(Distance) / MatchRules.BreachBlastRadius);
		FTacDamageInfo Info;
		Info.Damage = MatchRules.BreachBlastDamage * Falloff;
		Info.ArmorPenetration = 0.7f;
		Info.Region = ETacHitRegion::Chest;
		Info.Origin = GetActorLocation();
		Info.bEnvironmental = true;
		Character->ReceiveDamage(Info, Character->GetActorLocation());
	}
	MulticastDetonated();
}

void ATacBreachCore::MulticastDetonated_Implementation()
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	Mesh->SetVisibility(false);
	Light->SetIntensity(0.f);
	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	if (UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>())
	{
		Effects->PlayEffect(Presentation.CoreDetonationEffect, GetActorLocation());
	}
	UGameplayStatics::PlaySound2D(this, Presentation.CoreDetonation);
}

// ---------------------------------------------------------------------------------------------------------------------
// Interaction
// ---------------------------------------------------------------------------------------------------------------------

bool ATacBreachCore::CanInteract(const ATacCharacter& Character) const
{
	if (!Character.IsAlive() || IsActorBeingDestroyed())
	{
		return false;
	}
	if (State == ETacCoreState::Dropped)
	{
		return Character.GetSide() == ETacSide::Attack && !Character.GetInventory()->FindInSlot(ETacEquipSlot::Device);
	}
	return State == ETacCoreState::Seated && Character.GetSide() == ETacSide::Defense
		&& (!IsValid(Purger) || Purger == &Character)
		&& FVector::DistSquared(Character.GetActorLocation() - FVector(0., 0., 50.), GetActorLocation()) < FMath::Square(PurgeReach);
}

float ATacBreachCore::GetInteractDuration(const ATacCharacter& Character) const
{
	if (State != ETacCoreState::Seated)
	{
		return 0.f;
	}
	const UTacMatchRules& Rules = Character.GetMatchRules();
	return Character.GetInventory()->HasPurgeKit() ? Rules.PurgeTimeWithKit : Rules.PurgeTime;
}

FText ATacBreachCore::GetInteractPrompt(const ATacCharacter& Character) const
{
	return State == ETacCoreState::Seated ? NSLOCTEXT("Tac", "PurgeCore", "Purge Breach Core") : NSLOCTEXT("Tac", "TakeCore", "Take Breach Core");
}

void ATacBreachCore::OnInteractStarted(ATacCharacter& Character)
{
	Purger = &Character;
	ForceNetUpdate();
}

void ATacBreachCore::OnInteractCancelled(ATacCharacter& Character)
{
	if (Purger == &Character)
	{
		Purger = nullptr;
		ForceNetUpdate();
	}
}

void ATacBreachCore::OnInteractCompleted(ATacCharacter& Character)
{
	if (State == ETacCoreState::Dropped)
	{
		GiveTo(Character);
		return;
	}

	State = ETacCoreState::Purged;
	Purger = nullptr;
	OnRep_State();
	ForceNetUpdate();
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	if (UTacBreachRules* Rules = GameMode ? Cast<UTacBreachRules>(GameMode->GetObjectiveRules()) : nullptr)
	{
		Rules->NotifyCorePurged(*GameMode, Character);
	}
}

void ATacBreachCore::OnTouched(UPrimitiveComponent*, AActor* OtherActor, UPrimitiveComponent*, int32, bool, const FHitResult&)
{
	ATacCharacter* Character = Cast<ATacCharacter>(OtherActor);
	if (State != ETacCoreState::Dropped || !Character || !CanInteract(*Character))
	{
		return;
	}
	if (Character == DroppedBy && GetWorld()->GetTimeSeconds() - DropTime < CoreRepickDelay)
	{
		return;
	}
	GiveTo(*Character);
}

void ATacBreachCore::GiveTo(ATacCharacter& Character)
{
	if (Character.GetInventory()->GiveWeapon(UTacContent::Get().GetCatalog().BreachCore, 1, false))
	{
		if (ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>())
		{
			GameMode->AnnounceToSide(ETacSide::Attack, TacTags::Announce_CorePickedUp);
		}
		Destroy();
	}
}
