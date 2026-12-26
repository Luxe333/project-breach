#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/Interface.h"
#include "TacInteraction.generated.h"

class ATacCharacter;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UTacInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Something a character can use: seat the Core, purge it, swap a weapon. New game modes add objectives by implementing
 * this interface; the hold-to-use logic, progress and interruption rules are shared.
 */
class FPSGAME_API ITacInteractable
{
	GENERATED_BODY()

public:
	/** Evaluated on the server for authority and on the client for the prompt. */
	virtual bool CanInteract(const ATacCharacter& Character) const = 0;

	/** Seconds the key has to be held. 0 = instant. */
	virtual float GetInteractDuration(const ATacCharacter& Character) const { return 0.f; }

	/** "Seat Breach Core", "Purge", ... */
	virtual FText GetInteractPrompt(const ATacCharacter& Character) const = 0;

	//~ Server notifications
	virtual void OnInteractStarted(ATacCharacter& Character) {}
	virtual void OnInteractCancelled(ATacCharacter& Character) {}
	virtual void OnInteractCompleted(ATacCharacter& Character) = 0;
};

/** Replicated progress of a hold interaction. */
USTRUCT()
struct FTacInteractionState
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<AActor> Target;

	UPROPERTY()
	float StartTime = 0.f;

	UPROPERTY()
	float Duration = 0.f;

	bool IsActive() const { return Duration > 0.f; }
};

/** Finds interactables in front of the character and runs hold-to-use interactions on the server. */
UCLASS(ClassGroup = (Tactical), meta = (BlueprintSpawnableComponent))
class FPSGAME_API UTacInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacInteractionComponent();

	//~ Owner input (or server for bots)
	void BeginInteract();
	void EndInteract();

	/** Authority only. Also called by damage, death and phase changes. */
	void CancelInteraction();

	/** Authority only. Used by bots, which know what they want to use. */
	bool StartInteractionWith(AActor* Target);

	bool IsInteracting() const { return State.IsActive(); }
	float GetProgress() const;
	AActor* GetInteractionTarget() const { return State.Target; }

	/** Best candidate right now. Null if there is nothing to use. */
	AActor* FindTarget() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	ATacCharacter* GetCharacter() const;
	double GetServerNow() const;

	UFUNCTION(Server, Reliable)
	void ServerBeginInteract();

	UFUNCTION(Server, Reliable)
	void ServerEndInteract();

	UPROPERTY(Replicated)
	FTacInteractionState State;
};
