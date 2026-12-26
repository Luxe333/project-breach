#include "Equipment/TacSmokeVolume.h"

#include "Algo/Sort.h"
#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Core/TacTypes.h"
#include "Data/TacPresentationSet.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr float ExpandTime = 1.1f;
	constexpr float FadeTime = 2.f;
	constexpr int32 MaxCells = 420;

	/** Smoke needed between two points before one is hidden from the other. */
	constexpr double ObscuringDepth = 130.0;

	/** Smoke spreads sideways more easily than upwards. */
	constexpr double VerticalCost = 1.45;

	float SmokeHash(const FIntVector& Coord, uint32 Channel)
	{
		const uint32 Hash = HashCombineFast(GetTypeHash(Coord), Channel * 0x9E3779B9u);
		return static_cast<float>(Hash & 0xFFFF) / 65535.f;
	}
}

ATacSmokeVolume::ATacSmokeVolume()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);

	Puffs = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Puffs"));
	Puffs->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Puffs->SetCanEverAffectNavigation(false);
	Puffs->SetGenerateOverlapEvents(false);
	Puffs->SetCastShadow(false);
	Puffs->bReceivesDecals = false;
	RootComponent = Puffs;
}

void ATacSmokeVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacSmokeVolume, Duration, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATacSmokeVolume, Radius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ATacSmokeVolume, ReleaseTime, COND_InitialOnly);
}

void ATacSmokeVolume::InitializeSmoke(float InDuration, float InRadius)
{
	Duration = InDuration;
	Radius = InRadius;
	ReleaseTime = static_cast<float>(GetWorld()->GetTimeSeconds());
}

float ATacSmokeVolume::GetAge() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	return FMath::Max(0.f, static_cast<float>(Now) - ReleaseTime);
}

void ATacSmokeVolume::BeginPlay()
{
	Super::BeginPlay();
	FloodFill();

	if (UTacSmokeSubsystem* Subsystem = GetWorld()->GetSubsystem<UTacSmokeSubsystem>())
	{
		Subsystem->Register(this);
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
		Puffs->SetStaticMesh(Presentation.SmokePuffMesh);
		if (Presentation.SmokeMaterial)
		{
			Puffs->SetMaterial(0, Presentation.SmokeMaterial);
		}
		TArray<FTransform> Transforms;
		Transforms.Reserve(Cells.Num());
		for (const FCell& Cell : Cells)
		{
			Transforms.Emplace(FQuat::Identity, Cell.Center, FVector(UE_KINDA_SMALL_NUMBER));
		}
		Puffs->AddInstances(Transforms, false, true);
	}

	if (HasAuthority())
	{
		SetLifeSpan(Duration + FadeTime + 0.5f);
	}
}

void ATacSmokeVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTacSmokeSubsystem* Subsystem = GetWorld()->GetSubsystem<UTacSmokeSubsystem>())
	{
		Subsystem->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ATacSmokeVolume::FloodFill()
{
	// Dijkstra from the release point. Path length through open space, not straight distance, decides which cells fill,
	// so a doorway slows the cloud down and a wall stops it.
	struct FOpenCell
	{
		double Cost;
		FIntVector Coord;
		bool operator<(const FOpenCell& Other) const { return Cost < Other.Cost; }
	};

	const FVector Origin = GetActorLocation() + FVector(0., 0., CellSize * 0.45);
	const auto CenterOf = [&Origin](const FIntVector& Coord) { return Origin + FVector(Coord) * CellSize; };

	FCollisionQueryParams Params(SCENE_QUERY_STAT(TacSmokeFill), false, this);
	FCollisionObjectQueryParams StaticWorld(ECC_WorldStatic);

	TArray<FOpenCell> Open;
	TMap<FIntVector, double> BestCost;
	Open.HeapPush({ 0.0, FIntVector::ZeroValue });
	BestCost.Add(FIntVector::ZeroValue, 0.0);

	static const FIntVector Neighbours[6] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };

	Cells.Reset();
	CellLookup.Reset();
	while (Open.Num() > 0 && Cells.Num() < MaxCells)
	{
		FOpenCell Current;
		Open.HeapPop(Current, EAllowShrinking::No);
		if (CellLookup.Contains(Current.Coord) || Current.Cost > Radius)
		{
			continue;
		}

		FCell& Cell = Cells.AddDefaulted_GetRef();
		Cell.Coord = Current.Coord;
		Cell.Center = CenterOf(Current.Coord);
		Cell.FillTime = ExpandTime * static_cast<float>(FMath::Square(Current.Cost / FMath::Max(Radius, 1.f)));
		CellLookup.Add(Cell.Coord, Cells.Num() - 1);

		const FVector From = Cell.Center;
		for (const FIntVector& Step : Neighbours)
		{
			const FIntVector Next = Current.Coord + Step;
			if (CellLookup.Contains(Next))
			{
				continue;
			}
			// Octile-like cost: mixing straight distance in keeps the cloud round instead of diamond shaped.
			const FVector Offset = FVector(Next) * CellSize;
			const double Straight = FVector(Offset.X, Offset.Y, Offset.Z * VerticalCost).Size();
			const double Cost = FMath::Max(Straight, Current.Cost + CellSize * 0.35);
			const double* Known = BestCost.Find(Next);
			if (Cost > Radius || (Known && *Known <= Cost))
			{
				continue;
			}
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, From, CenterOf(Next), StaticWorld, Params))
			{
				continue;
			}
			BestCost.Add(Next, Cost);
			Open.HeapPush({ Cost, Next });
		}
	}
}

float ATacSmokeVolume::GetCellDensity(const FCell& Cell, float Age) const
{
	if (Age < Cell.ClearedUntil)
	{
		return 0.f;
	}
	const float FadeIn = FMath::Clamp((Age - Cell.FillTime) / 0.25f, 0.f, 1.f);
	const float Refill = Cell.ClearedUntil > 0.f ? FMath::Clamp((Age - Cell.ClearedUntil) / 0.8f, 0.f, 1.f) : 1.f;
	const float FadeOut = 1.f - FMath::Clamp((Age - Duration) / FadeTime, 0.f, 1.f);
	return FadeIn * Refill * FadeOut;
}

const ATacSmokeVolume::FCell* ATacSmokeVolume::FindCell(const FVector& Point) const
{
	const FVector Local = (Point - GetActorLocation() - FVector(0., 0., CellSize * 0.45)) / CellSize;
	const FIntVector Coord(FMath::RoundToInt32(Local.X), FMath::RoundToInt32(Local.Y), FMath::RoundToInt32(Local.Z));
	const int32* Index = CellLookup.Find(Coord);
	return Index ? &Cells[*Index] : nullptr;
}

bool ATacSmokeVolume::ContainsPoint(const FVector& Point) const
{
	const FCell* Cell = FindCell(Point);
	return Cell && GetCellDensity(*Cell, GetAge()) > 0.5f;
}

double ATacSmokeVolume::GetObscuredLength(const FVector& Start, const FVector& End, double MaxNeeded) const
{
	// Reject segments that do not come near the cloud.
	const FVector Center = GetActorLocation();
	if (FMath::PointDistToSegmentSquared(Center, Start, End) > FMath::Square(Radius + CellSize * 2.0))
	{
		return 0.0;
	}

	const FVector Delta = End - Start;
	const double Length = Delta.Size();
	const double Step = CellSize * 0.4;
	const FVector Direction = Length > 0.0 ? Delta / Length : FVector::ZeroVector;

	// March only the part of the segment inside the bounding sphere.
	const double Closest = (Center - Start) | Direction;
	const double Reach = Radius + CellSize * 2.0;
	const double From = FMath::Max(0.0, Closest - Reach);
	const double To = FMath::Min(Length, Closest + Reach);

	const float Age = GetAge();
	double Obscured = 0.0;
	for (double Distance = From; Distance <= To; Distance += Step)
	{
		const FCell* Cell = FindCell(Start + Direction * Distance);
		if (Cell && GetCellDensity(*Cell, Age) > 0.5f)
		{
			Obscured += Step;
			if (Obscured >= MaxNeeded)
			{
				break;
			}
		}
	}
	return Obscured;
}

void ATacSmokeVolume::MulticastDisperse_Implementation(FVector_NetQuantize Location, float InRadius, float InDuration)
{
	const float Until = GetAge() + InDuration;
	for (FCell& Cell : Cells)
	{
		const double Distance = FVector::Dist(Cell.Center, Location);
		if (Distance < InRadius)
		{
			// The centre stays open longest.
			Cell.ClearedUntil = Until - InDuration * 0.5f * static_cast<float>(Distance / InRadius);
			LastClearedUntil = FMath::Max(LastClearedUntil, Cell.ClearedUntil);
		}
	}
}

void ATacSmokeVolume::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() == NM_DedicatedServer)
	{
		SetActorTickEnabled(false);
		return;
	}

	// Instances only move while the cloud grows, refills or fades.
	const float Age = GetAge();
	const bool bChanging = Age < ExpandTime + 0.6f || Age > Duration - 0.1f || Age < LastClearedUntil + 1.f;
	if (bChanging)
	{
		UpdateVisuals(Age);
	}
}

void ATacSmokeVolume::UpdateVisuals(float Age)
{
	if (Puffs->GetInstanceCount() != Cells.Num())
	{
		return;
	}
	TArray<FTransform> Transforms;
	Transforms.Reserve(Cells.Num());
	for (const FCell& Cell : Cells)
	{
		const float Density = FMath::SmoothStep(0.f, 1.f, GetCellDensity(Cell, Age));
		const FVector Jitter((SmokeHash(Cell.Coord, 1) - 0.5f) * 34.f, (SmokeHash(Cell.Coord, 2) - 0.5f) * 34.f, (SmokeHash(Cell.Coord, 3) - 0.5f) * 26.f);
		// The puff mesh has a radius of 50 cm. Overlap neighbours generously so there are no gaps to peek through.
		const double Scale = FMath::Max(0.001, Density * (CellSize / 50.0) * (0.92 + 0.3 * SmokeHash(Cell.Coord, 4)));
		const FRotator Spin(SmokeHash(Cell.Coord, 5) * 360.f, SmokeHash(Cell.Coord, 6) * 360.f, 0.f);
		Transforms.Emplace(Spin.Quaternion(), Cell.Center + Jitter, FVector(Scale));
	}
	Puffs->BatchUpdateInstancesTransforms(0, Transforms, true, true, true);
}

bool UTacSmokeSubsystem::IsPointInSmoke(const FVector& Point) const
{
	return Volumes.ContainsByPredicate([&Point](const TWeakObjectPtr<ATacSmokeVolume>& Volume)
	{
		return Volume.IsValid() && Volume->ContainsPoint(Point);
	});
}

bool UTacSmokeSubsystem::IsSegmentObscured(const FVector& Start, const FVector& End) const
{
	double Total = 0.0;
	for (const TWeakObjectPtr<ATacSmokeVolume>& Volume : Volumes)
	{
		if (Volume.IsValid())
		{
			Total += Volume->GetObscuredLength(Start, End, ObscuringDepth - Total);
			if (Total >= ObscuringDepth)
			{
				return true;
			}
		}
	}
	return false;
}

void UTacSmokeSubsystem::Disperse(const FVector& Location, float Radius, float Duration)
{
	for (const TWeakObjectPtr<ATacSmokeVolume>& Volume : Volumes)
	{
		if (Volume.IsValid() && Volume->HasAuthority())
		{
			Volume->MulticastDisperse(Location, Radius, Duration);
		}
	}
}
