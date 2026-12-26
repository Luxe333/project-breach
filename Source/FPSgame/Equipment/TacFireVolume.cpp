#include "Equipment/TacFireVolume.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "CollisionQueryParams.h"
#include "Components/AudioComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/TacSmokeVolume.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "TimerManager.h"

namespace
{
	constexpr float FireUpdateInterval = 0.2f;
	constexpr float FireSpreadTime = 0.8f;
	constexpr double FireMaxStepUp = 45.0;
	constexpr double FireMaxStepDown = 120.0;
	constexpr int32 FireMaxCells = 60;
}

ATacFireVolume::ATacFireVolume()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void ATacFireVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacFireVolume, Definition, COND_InitialOnly);
}

void ATacFireVolume::InitializeFire(const UTacThrowableDefinition* InDefinition)
{
	Definition = InDefinition;
}

void ATacFireVolume::BeginPlay()
{
	Super::BeginPlay();
	StartTime = GetWorld()->GetTimeSeconds();
	if (!Definition)
	{
		return;
	}
	Spread();
	GetWorldTimerManager().SetTimer(UpdateTimer, this, &ATacFireVolume::UpdateFire, FireUpdateInterval, true, 0.f);
	if (HasAuthority())
	{
		SetLifeSpan(Definition->EffectDuration + 0.5f);
	}
	if (GetNetMode() != NM_DedicatedServer && Definition->LoopSound)
	{
		LoopAudio = UGameplayStatics::SpawnSoundAttached(Definition->LoopSound, RootComponent, NAME_None, FVector::ZeroVector,
			EAttachLocation::KeepRelativeOffset, true, 1.f, 1.f, 0.f, UTacContent::Get().GetPresentation().ObjectiveAttenuation);
	}
}

void ATacFireVolume::Spread()
{
	const UWorld* World = GetWorld();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacFireSpread), false, this);
	const FCollisionObjectQueryParams StaticWorld(ECC_WorldStatic);
	const FVector Origin = GetActorLocation();
	const float Radius = Definition->EffectRadius;

	TSet<FIntPoint> Visited;
	FCell& First = Cells.AddDefaulted_GetRef();
	First.Ground = Origin;
	Visited.Add(First.Coord);

	static const FIntPoint Neighbours[8] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } };

	// Breadth first: the cell array doubles as the queue.
	for (int32 Head = 0; Head < Cells.Num() && Cells.Num() < FireMaxCells; ++Head)
	{
		const FCell Current = Cells[Head];
		for (const FIntPoint& Step : Neighbours)
		{
			const FIntPoint Next = Current.Coord + Step;
			const FVector Flat = Origin + FVector(Next.X, Next.Y, 0.) * CellSize;
			if (Cells.Num() >= FireMaxCells || Visited.Contains(Next) || FVector::Dist2D(Flat, Origin) > Radius)
			{
				continue;
			}
			Visited.Add(Next);

			// Walls stop the fire, small steps do not.
			const FVector From = Current.Ground + FVector(0., 0., FireMaxStepUp);
			const FVector Above(Flat.X, Flat.Y, From.Z);
			FHitResult Hit;
			if (World->LineTraceSingleByObjectType(Hit, From, Above, StaticWorld, Params))
			{
				continue;
			}
			const FVector Below = Above - FVector(0., 0., FireMaxStepUp + FireMaxStepDown);
			if (!World->LineTraceSingleByObjectType(Hit, Above, Below, StaticWorld, Params) || Hit.ImpactNormal.Z < 0.5)
			{
				continue;
			}
			FCell& Cell = Cells.AddDefaulted_GetRef();
			Cell.Coord = Next;
			Cell.Ground = Hit.ImpactPoint;
			Cell.IgniteTime = FireSpreadTime * static_cast<float>(FVector::Dist2D(Flat, Origin) / FMath::Max(Radius, 1.f));
		}
	}
}

bool ATacFireVolume::IsBurning(const FVector& FeetLocation) const
{
	const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
	if (!Definition || Age > Definition->EffectDuration)
	{
		return false;
	}
	return Cells.ContainsByPredicate([&FeetLocation, Age](const FCell& Cell)
	{
		return !Cell.bExtinguished && Age >= Cell.IgniteTime
			&& FMath::Abs(FeetLocation.X - Cell.Ground.X) < CellSize * 0.62
			&& FMath::Abs(FeetLocation.Y - Cell.Ground.Y) < CellSize * 0.62
			&& FMath::Abs(FeetLocation.Z - Cell.Ground.Z) < 70.0;
	});
}

void ATacFireVolume::UpdateFire()
{
	const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);

	// Smoke starves the fire. Both volumes are deterministic, so clients and server agree cell by cell.
	const UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>();
	int32 NumBurning = 0;
	for (FCell& Cell : Cells)
	{
		if (!Cell.bExtinguished && Smoke && Smoke->IsPointInSmoke(Cell.Ground + FVector(0., 0., 60.)))
		{
			Cell.bExtinguished = true;
		}
		NumBurning += Cell.bExtinguished ? 0 : 1;
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateVisuals(Age, NumBurning);
	}
	if (!HasAuthority())
	{
		return;
	}
	if (NumBurning == 0)
	{
		MulticastExtinguished();
		GetWorldTimerManager().ClearTimer(UpdateTimer);
		SetLifeSpan(0.6f);
		return;
	}

	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		ATacCharacter* Character = *It;
		const FVector Feet = Character->GetActorLocation() - FVector(0., 0., Character->GetSimpleCollisionHalfHeight());
		if (!Character->IsAlive() || !IsBurning(Feet))
		{
			continue;
		}
		FTacDamageInfo Info;
		Info.Damage = Definition->EffectDamage * FireUpdateInterval;
		Info.ArmorPenetration = 1.f;
		Info.Region = ETacHitRegion::Leg;
		Info.Instigator = Cast<AController>(GetOwner());
		Info.Source = Definition;
		Info.Origin = GetActorLocation();
		Character->ReceiveDamage(Info, Feet);
	}
}

void ATacFireVolume::UpdateVisuals(float Age, int32 NumBurning)
{
	if (Age > Definition->EffectDuration - 0.4f || NumBurning == 0)
	{
		StopVisuals();
		return;
	}

	UNiagaraSystem* FireEffect = UTacContent::Get().GetPresentation().FireEffect;
	if (!FireEffect)
	{
		return;
	}
	// Flames[N] belongs to Cells[N]; cells are sorted by distance, hence by ignition time.
	while (NumVisualized < Cells.Num() && Cells[NumVisualized].IgniteTime <= Age)
	{
		const FCell& Cell = Cells[NumVisualized++];
		Flames.Add(Cell.bExtinguished ? nullptr
			: UNiagaraFunctionLibrary::SpawnSystemAtLocation(GetWorld(), FireEffect, Cell.Ground, FRotator::ZeroRotator, FVector(FMath::FRandRange(0.85f, 1.2f)), true));
	}
	for (int32 Index = 0; Index < Flames.Num(); ++Index)
	{
		if (Flames[Index] && Cells[Index].bExtinguished)
		{
			Flames[Index]->Deactivate();
			Flames[Index] = nullptr;
		}
	}
}

void ATacFireVolume::StopVisuals()
{
	for (UNiagaraComponent* Flame : Flames)
	{
		if (Flame)
		{
			Flame->Deactivate();
		}
	}
	Flames.Reset();
	NumVisualized = Cells.Num();
	if (LoopAudio)
	{
		LoopAudio->FadeOut(0.4f, 0.f);
		LoopAudio = nullptr;
	}
}

void ATacFireVolume::MulticastExtinguished_Implementation()
{
	for (FCell& Cell : Cells)
	{
		Cell.bExtinguished = true;
	}
	StopVisuals();
}
