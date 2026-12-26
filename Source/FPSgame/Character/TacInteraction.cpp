#include "Character/TacInteraction.h"

#include "Character/TacCharacter.h"
#include "CollisionQueryParams.h"
#include "Core/TacTypes.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr double InteractReach = 190.0;
	constexpr double InteractSearchRadius = 130.0;
	constexpr double InteractMinFacing = 0.3;
}

UTacInteractionComponent::UTacInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

void UTacInteractionComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UTacInteractionComponent, State);
}

ATacCharacter* UTacInteractionComponent::GetCharacter() const
{
	return Cast<ATacCharacter>(GetOwner());
}

double UTacInteractionComponent::GetServerNow() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? GameState->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
}

AActor* UTacInteractionComponent::FindTarget() const
{
	const ATacCharacter* Character = GetCharacter();
	if (!Character || !Character->IsAlive())
	{
		return nullptr;
	}

	const FVector Eye = Character->GetShotOrigin();
	const FVector Look = Character->GetBaseAimRotation().Vector();

	TArray<FOverlapResult> Overlaps;
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacInteract), false, Character);
	GetWorld()->OverlapMultiByChannel(Overlaps, Eye + Look * InteractSearchRadius * 0.6, FQuat::Identity, TacCollision::Interact,
		FCollisionShape::MakeSphere(InteractSearchRadius), Params);

	// Prefer what the player is looking at. Volumes the player stands in (objective sites) always qualify.
	AActor* Best = nullptr;
	double BestScore = -TNumericLimits<double>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		const ITacInteractable* Interactable = Cast<ITacInteractable>(Actor);
		if (!Interactable || !Interactable->CanInteract(*Character))
		{
			continue;
		}

		const FBox Bounds = Actor->GetComponentsBoundingBox(true);
		const bool bInside = Bounds.IsInsideOrOn(Character->GetActorLocation());
		const FVector ToTarget = Bounds.GetClosestPointTo(Eye + Look * 60.0) - Eye;
		const double Facing = ToTarget.GetSafeNormal() | Look;
		if (!bInside && (ToTarget.Size() > InteractReach || Facing < InteractMinFacing))
		{
			continue;
		}
		const double Score = bInside ? 0.5 : Facing;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Actor;
		}
	}
	return Best;
}

void UTacInteractionComponent::BeginInteract()
{
	if (GetOwner()->HasAuthority())
	{
		ServerBeginInteract_Implementation();
	}
	else
	{
		ServerBeginInteract();
	}
}

void UTacInteractionComponent::EndInteract()
{
	if (GetOwner()->HasAuthority())
	{
		CancelInteraction();
	}
	else
	{
		ServerEndInteract();
	}
}

void UTacInteractionComponent::ServerBeginInteract_Implementation()
{
	// The client only says "use". What is used is decided here.
	StartInteractionWith(FindTarget());
}

void UTacInteractionComponent::ServerEndInteract_Implementation()
{
	CancelInteraction();
}

bool UTacInteractionComponent::StartInteractionWith(AActor* Target)
{
	ATacCharacter* Character = GetCharacter();
	ITacInteractable* Interactable = Cast<ITacInteractable>(Target);
	if (!Interactable || State.IsActive() || !Character->IsAlive() || !Interactable->CanInteract(*Character))
	{
		return false;
	}

	const float Duration = Interactable->GetInteractDuration(*Character);
	if (Duration <= 0.f)
	{
		Interactable->OnInteractCompleted(*Character);
		return true;
	}

	State.Target = Target;
	State.StartTime = static_cast<float>(GetServerNow());
	State.Duration = Duration;
	Interactable->OnInteractStarted(*Character);
	SetComponentTickEnabled(true);
	GetOwner()->ForceNetUpdate();
	return true;
}

void UTacInteractionComponent::CancelInteraction()
{
	if (!State.IsActive())
	{
		return;
	}
	AActor* Target = State.Target;
	State = FTacInteractionState();
	SetComponentTickEnabled(false);
	GetOwner()->ForceNetUpdate();
	if (ITacInteractable* Interactable = Cast<ITacInteractable>(Target))
	{
		Interactable->OnInteractCancelled(*GetCharacter());
	}
}

void UTacInteractionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!GetOwner()->HasAuthority() || !State.IsActive())
	{
		return;
	}

	ATacCharacter* Character = GetCharacter();
	ITacInteractable* Interactable = Cast<ITacInteractable>(State.Target.Get());
	if (!Interactable || !Character->IsAlive() || !Interactable->CanInteract(*Character))
	{
		CancelInteraction();
		return;
	}

	if (GetServerNow() >= State.StartTime + State.Duration)
	{
		State = FTacInteractionState();
		SetComponentTickEnabled(false);
		GetOwner()->ForceNetUpdate();
		Interactable->OnInteractCompleted(*Character);
	}
}

float UTacInteractionComponent::GetProgress() const
{
	return State.IsActive() ? FMath::Clamp(static_cast<float>(GetServerNow() - State.StartTime) / State.Duration, 0.f, 1.f) : 0.f;
}
