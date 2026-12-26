#include "Character/TacHitboxComponent.h"

#include "Components/SkeletalMeshComponent.h"
#include "Core/TacContent.h"
#include "Data/TacHitboxSet.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Settings/TacProjectSettings.h"

namespace
{
	/** Extra history beyond the rewind limit so interpolation always has a frame on both sides. */
	constexpr double HistoryMargin = 0.1;

	/**
	 * When a ray passes through several volumes of one body, the most decisive one wins. Raised arms and weapons
	 * therefore never shield the head, which would make headshots depend on the victim's animation.
	 */
	int32 RegionPriority(ETacHitRegion Region)
	{
		switch (Region)
		{
		case ETacHitRegion::Head:		return 4;
		case ETacHitRegion::Chest:		return 3;
		case ETacHitRegion::Abdomen:	return 3;
		case ETacHitRegion::Leg:		return 2;
		case ETacHitRegion::Arm:		return 1;
		default:						return 0;
		}
	}
}

UTacHitboxComponent::UTacHitboxComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = true;
}

void UTacHitboxComponent::SetMesh(USkeletalMeshComponent* InMesh)
{
	if (Mesh)
	{
		RemoveTickPrerequisiteComponent(Mesh);
	}
	Mesh = InMesh;
	if (Mesh)
	{
		// Record after the pose of this frame has been evaluated.
		AddTickPrerequisiteComponent(Mesh);
	}
}

void UTacHitboxComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UTacHitboxSubsystem* Subsystem = GetWorld()->GetSubsystem<UTacHitboxSubsystem>())
	{
		Subsystem->Register(this);
	}
	// Only the authority needs history.
	SetComponentTickEnabled(GetOwner()->HasAuthority());
}

void UTacHitboxComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UTacHitboxSubsystem* Subsystem = GetWorld()->GetSubsystem<UTacHitboxSubsystem>())
	{
		Subsystem->Unregister(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UTacHitboxComponent::CaptureFrame(FTacHitboxFrame& OutFrame) const
{
	OutFrame.Time = GetWorld()->GetTimeSeconds();
	OutFrame.Center = GetOwner()->GetActorLocation();
	OutFrame.BoundingRadius = 0.f;
	OutFrame.Points.Reset();

	if (const ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		const UCharacterMovementComponent* Movement = Character->GetCharacterMovement();
		OutFrame.Speed2D = static_cast<float>(Movement->Velocity.Size2D());
		OutFrame.bAirborne = Movement->IsFalling();
		OutFrame.bCrouched = Character->IsCrouched();
	}

	if (!Mesh)
	{
		return;
	}

	for (const FTacHitboxDefinition& Box : UTacContent::Get().GetHitboxes().Hitboxes)
	{
		const FName EndBone = Box.EndBone.IsNone() ? Box.StartBone : Box.EndBone;
		const FVector Start = Mesh->GetSocketTransform(Box.StartBone).TransformPosition(Box.StartOffset) - OutFrame.Center;
		const FVector End = Mesh->GetSocketTransform(EndBone).TransformPosition(Box.EndOffset) - OutFrame.Center;
		OutFrame.Points.Add(FVector3f(Start));
		OutFrame.Points.Add(FVector3f(End));
		OutFrame.BoundingRadius = FMath::Max3(OutFrame.BoundingRadius,
			static_cast<float>(Start.Size()) + Box.Radius, static_cast<float>(End.Size()) + Box.Radius);
	}
}

void UTacHitboxComponent::PushFrame(FTacHitboxFrame&& Frame)
{
	const double Oldest = Frame.Time - (UTacProjectSettings::Get().MaxLagCompensation + HistoryMargin);
	History.Add(MoveTemp(Frame));

	int32 NumExpired = 0;
	while (NumExpired < History.Num() - 2 && History[NumExpired + 1].Time < Oldest)
	{
		++NumExpired;
	}
	if (NumExpired > 0)
	{
		History.RemoveAt(0, NumExpired, EAllowShrinking::No);
	}
}

void UTacHitboxComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	FTacHitboxFrame Frame;
	CaptureFrame(Frame);
	PushFrame(MoveTemp(Frame));
}

void UTacHitboxComponent::GetFrameAt(double WorldTime, FTacHitboxFrame& OutFrame) const
{
	if (History.Num() == 0)
	{
		CaptureFrame(OutFrame);
		return;
	}
	if (WorldTime >= History.Last().Time)
	{
		OutFrame = History.Last();
		return;
	}
	if (WorldTime <= History[0].Time)
	{
		OutFrame = History[0];
		return;
	}

	// Newest frame that is not later than the requested time.
	int32 Lower = History.Num() - 2;
	while (Lower > 0 && History[Lower].Time > WorldTime)
	{
		--Lower;
	}
	const FTacHitboxFrame& From = History[Lower];
	const FTacHitboxFrame& To = History[Lower + 1];
	if (From.Points.Num() != To.Points.Num())
	{
		OutFrame = From;
		return;
	}

	const double Span = FMath::Max(To.Time - From.Time, UE_DOUBLE_SMALL_NUMBER);
	const float Alpha = static_cast<float>(FMath::Clamp((WorldTime - From.Time) / Span, 0.0, 1.0));

	OutFrame.Time = WorldTime;
	OutFrame.Center = FMath::Lerp(From.Center, To.Center, static_cast<double>(Alpha));
	OutFrame.BoundingRadius = FMath::Max(From.BoundingRadius, To.BoundingRadius);
	OutFrame.Speed2D = FMath::Lerp(From.Speed2D, To.Speed2D, Alpha);
	OutFrame.bAirborne = From.bAirborne;
	OutFrame.bCrouched = From.bCrouched;
	OutFrame.Points.SetNumUninitialized(From.Points.Num());
	for (int32 Index = 0; Index < From.Points.Num(); ++Index)
	{
		OutFrame.Points[Index] = FMath::Lerp(From.Points[Index], To.Points[Index], Alpha);
	}
}

bool UTacHitboxComponent::RayCapsule(const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, double Radius,
	double& OutEntry, double& OutExit)
{
	// Intersection of a ray with the Minkowski sum of segment AB and a sphere: infinite cylinder first, then the caps.
	double Entry = TNumericLimits<double>::Max();
	double Exit = -TNumericLimits<double>::Max();

	const auto Accept = [&Entry, &Exit](double Distance)
	{
		Entry = FMath::Min(Entry, Distance);
		Exit = FMath::Max(Exit, Distance);
	};

	const FVector Axis = B - A;
	const FVector ToStart = Start - A;
	const double AxisLengthSq = Axis | Axis;
	const double AxisDotDir = Axis | Direction;
	const double AxisDotStart = Axis | ToStart;

	const double QuadA = AxisLengthSq - AxisDotDir * AxisDotDir;
	if (AxisLengthSq > UE_DOUBLE_SMALL_NUMBER && QuadA > UE_DOUBLE_KINDA_SMALL_NUMBER)
	{
		const double QuadB = AxisLengthSq * (ToStart | Direction) - AxisDotStart * AxisDotDir;
		const double QuadC = AxisLengthSq * (ToStart | ToStart) - AxisDotStart * AxisDotStart - Radius * Radius * AxisLengthSq;
		const double Discriminant = QuadB * QuadB - QuadA * QuadC;
		if (Discriminant < 0.0)
		{
			return false;	// Misses even the infinite cylinder.
		}
		const double Root = FMath::Sqrt(Discriminant);
		for (const double Distance : { (-QuadB - Root) / QuadA, (-QuadB + Root) / QuadA })
		{
			const double Along = AxisDotStart + Distance * AxisDotDir;
			if (Along > 0.0 && Along < AxisLengthSq)
			{
				Accept(Distance);
			}
		}
	}

	for (int32 CapIndex = 0; CapIndex < 2; ++CapIndex)
	{
		const FVector Offset = Start - (CapIndex == 0 ? A : B);
		const double HalfB = Offset | Direction;
		const double C = (Offset | Offset) - Radius * Radius;
		const double Discriminant = HalfB * HalfB - C;
		if (Discriminant < 0.0)
		{
			continue;
		}
		const double Root = FMath::Sqrt(Discriminant);
		for (const double Distance : { -HalfB - Root, -HalfB + Root })
		{
			// Only the outward half of each cap sphere belongs to the capsule surface.
			const double Along = AxisDotStart + Distance * AxisDotDir;
			if (CapIndex == 0 ? Along <= 0.0 : Along >= AxisLengthSq)
			{
				Accept(Distance);
			}
		}
	}

	if (Exit < 0.0 || Entry > Exit)
	{
		return false;
	}
	OutEntry = FMath::Max(Entry, 0.0);	// Starting inside counts as an immediate hit.
	OutExit = Exit;
	return true;
}

bool UTacHitboxComponent::RaycastFrame(const FTacHitboxFrame& Frame, const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const
{
	// Broad phase: distance between the bounding sphere and the ray segment.
	const double Closest = FMath::Clamp((Frame.Center - Start) | Direction, 0.0, static_cast<double>(Length));
	if (FVector::DistSquared(Start + Direction * Closest, Frame.Center) > FMath::Square(static_cast<double>(Frame.BoundingRadius)))
	{
		return false;
	}

	const TArray<FTacHitboxDefinition>& Boxes = UTacContent::Get().GetHitboxes().Hitboxes;
	int32 BestPriority = 0;
	double BodyExit = 0.0;
	for (int32 Index = 0; Index < Boxes.Num() && Index * 2 + 1 < Frame.Points.Num(); ++Index)
	{
		const FVector A = Frame.Center + FVector(Frame.Points[Index * 2]);
		const FVector B = Frame.Center + FVector(Frame.Points[Index * 2 + 1]);
		double Entry = 0.0;
		double Exit = 0.0;
		if (!RayCapsule(Start, Direction, A, B, Boxes[Index].Radius, Entry, Exit) || Entry > Length)
		{
			continue;
		}

		BodyExit = FMath::Max(BodyExit, Exit);
		const int32 Priority = RegionPriority(Boxes[Index].Region);
		if (Priority > BestPriority || (Priority == BestPriority && Entry < OutHit.Distance))
		{
			BestPriority = Priority;
			OutHit.Region = Boxes[Index].Region;
			OutHit.Distance = static_cast<float>(Entry);
			OutHit.Point = Start + Direction * Entry;
			OutHit.Normal = (OutHit.Point - FMath::ClosestPointOnSegment(OutHit.Point, A, B)).GetSafeNormal();
		}
	}

	if (BestPriority == 0)
	{
		return false;
	}
	OutHit.ExitDistance = static_cast<float>(BodyExit);
	OutHit.Actor = GetOwner();
	return true;
}

bool UTacHitboxComponent::Raycast(double WorldTime, const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const
{
	FTacHitboxFrame Frame;
	GetFrameAt(WorldTime, Frame);
	return RaycastFrame(Frame, Start, Direction, Length, OutHit);
}

bool UTacHitboxComponent::RaycastCurrent(const FVector& Start, const FVector& Direction, float Length, FTacHitboxHit& OutHit) const
{
	FTacHitboxFrame Frame;
	CaptureFrame(Frame);
	return RaycastFrame(Frame, Start, Direction, Length, OutHit);
}

float UTacHitboxComponent::GetMinRecentSpeed(double Window) const
{
	float Lowest = static_cast<float>(GetOwner()->GetVelocity().Size2D());
	const double Oldest = GetWorld()->GetTimeSeconds() - Window;
	for (int32 Index = History.Num() - 1; Index >= 0 && History[Index].Time >= Oldest; --Index)
	{
		Lowest = FMath::Min(Lowest, History[Index].Speed2D);
	}
	return Lowest;
}

bool UTacHitboxComponent::WasRecentlyGrounded(double Window) const
{
	const double Oldest = GetWorld()->GetTimeSeconds() - Window;
	for (int32 Index = History.Num() - 1; Index >= 0 && History[Index].Time >= Oldest; --Index)
	{
		if (!History[Index].bAirborne)
		{
			return true;
		}
	}
	return false;
}

bool UTacHitboxComponent::WasRecentlyCrouched(double Window) const
{
	const double Oldest = GetWorld()->GetTimeSeconds() - Window;
	for (int32 Index = History.Num() - 1; Index >= 0 && History[Index].Time >= Oldest; --Index)
	{
		if (History[Index].bCrouched)
		{
			return true;
		}
	}
	return false;
}

bool UTacHitboxSubsystem::Raycast(double RewindTime, const FVector& Start, const FVector& Direction, float Length,
	TConstArrayView<const AActor*> IgnoredActors, FTacHitboxHit& OutHit) const
{
	bool bAnyHit = false;
	for (const TWeakObjectPtr<UTacHitboxComponent>& Weak : Components)
	{
		const UTacHitboxComponent* Component = Weak.Get();
		if (!Component || !Component->IsHittable() || IgnoredActors.Contains(Component->GetOwner()))
		{
			continue;
		}

		FTacHitboxHit Candidate;
		const bool bHit = RewindTime >= 0.0
			? Component->Raycast(RewindTime, Start, Direction, Length, Candidate)
			: Component->RaycastCurrent(Start, Direction, Length, Candidate);
		if (bHit && (!bAnyHit || Candidate.Distance < OutHit.Distance))
		{
			OutHit = Candidate;
			bAnyHit = true;
		}
	}
	return bAnyHit;
}
