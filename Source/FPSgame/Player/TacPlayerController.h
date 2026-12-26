#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "Cosmetics/TacCosmetics.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "TacPlayerController.generated.h"

class ATacCharacter;
class UInputMappingContext;
class UTacItemDefinition;
class UTacTeamViewComponent;
struct FInputActionValue;

DECLARE_MULTICAST_DELEGATE_TwoParams(FTacHitConfirmedSignature, ETacHitRegion, bool /*bKilled*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTacDamageTakenSignature, const FVector& /*Origin*/, float /*Amount*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FTacAnnouncementSignature, const FGameplayTag&);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTacPurchaseResultSignature, const UTacItemDefinition*, ETacPurchaseResult);
DECLARE_MULTICAST_DELEGATE_OneParam(FTacToggleSignature, bool /*bPressed*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FTacCoinsSignature, int32 /*Coins*/, int32 /*Kills*/);

/**
 * The human player: reads input, forwards intent to the character, asks the server to buy things and picks what to
 * watch after death. It raises events for the HUD but does not know the HUD.
 */
UCLASS()
class FPSGAME_API ATacPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ATacPlayerController();

	ATacCharacter* GetTacCharacter() const;
	UTacTeamViewComponent* GetTeamView() const { return TeamView; }

	/** Character the player looks through: their own, or a spectated team-mate. */
	ATacCharacter* GetViewedCharacter() const;
	bool IsSpectatingOther() const;

	/** Looks through another actor instead of the own eyes, e.g. for development cameras. Null returns to normal. */
	void SetViewOverride(AActor* Actor) { ViewOverride = Actor; }

	/** Applies the current key bindings. */
	void RebuildInputMappings();

	/** While a menu is open, look and weapon input are ignored. Movement stays available in the buy menu. */
	void SetMenuOpen(bool bOpen, bool bAllowMovement);
	bool IsMenuOpen() const { return bMenuOpen; }

	//~ Requests to the server
	void RequestPurchase(const UTacItemDefinition* Item);
	void RequestRefund(const UTacItemDefinition* Item);
	void RequestPreset(int32 PresetIndex);

	UFUNCTION(Server, Reliable)
	void ServerRequestTeam(ETacTeam Team);

	UFUNCTION(Server, Reliable)
	void ServerSetPlayerName(const FString& NewName);

	UFUNCTION(Server, Reliable)
	void ServerRequestRematch();

	/** The weapon finishes this player has equipped in their locker. */
	UFUNCTION(Server, Reliable)
	void ServerSetCosmetics(const TArray<FTacSkinChoice>& Choices);

	//~ Feedback from the server
	UFUNCTION(Client, Unreliable)
	void ClientConfirmHit(ETacHitRegion Region, bool bKilled);

	UFUNCTION(Client, Unreliable)
	void ClientDamageTaken(FVector_NetQuantize Origin, float HealthLost, float ArmorLost);

	UFUNCTION(Client, Reliable)
	void ClientAnnounce(FGameplayTag Cue);

	/** The match is over: files the result in the player's career once the final statistics have arrived. */
	UFUNCTION(Client, Reliable)
	void ClientMatchFinished();

	/** Coins earned in the round that just ended. Stored in the locker on this computer. */
	UFUNCTION(Client, Reliable)
	void ClientRoundCoins(uint8 Coins, uint8 Kills);

	//~ Events for the HUD
	FTacHitConfirmedSignature OnHitConfirmed;
	FTacDamageTakenSignature OnDamageTaken;
	FTacAnnouncementSignature OnAnnouncement;
	FTacPurchaseResultSignature OnPurchaseResult;
	FTacToggleSignature OnBuyMenuKey;
	FTacToggleSignature OnScoreboardKey;
	FTacToggleSignature OnPauseKey;
	FTacCoinsSignature OnCoinsAwarded;

	//~ APlayerController
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void AcknowledgePossession(APawn* InPawn) override;

protected:
	virtual void BeginPlay() override;

private:
	//~ Input handlers
	void HandleMove(const FInputActionValue& Value);
	void HandleLook(const FInputActionValue& Value);
	void HandleJump();
	void HandleJumpReleased();
	void HandleCrouch();
	void HandleCrouchReleased();
	void HandleWalk();
	void HandleWalkReleased();
	void HandleSprint();
	void HandleSprintReleased();
	void HandleFire();
	void HandleFireReleased();
	void HandleAltFire();
	void HandleAltFireReleased();
	void HandleReload();
	void HandleInspect();
	void HandleInteract();
	void HandleInteractReleased();
	void HandleDrop();
	void HandleSlot(ETacEquipSlot Slot);
	void HandleCycle(int32 Direction);
	void HandleLastWeapon();
	void HandleBuyMenu() { OnBuyMenuKey.Broadcast(true); }
	void HandleScoreboard() { OnScoreboardKey.Broadcast(true); }
	void HandleScoreboardReleased() { OnScoreboardKey.Broadcast(false); }
	void HandlePause() { OnPauseKey.Broadcast(true); }

	/** The character, if gameplay input may reach it right now. */
	ATacCharacter* GetControllable() const;

	//~ Spectating
	void UpdateSpectating();
	void SpectateNext(int32 Direction);

	UFUNCTION(Server, Reliable)
	void ServerPurchase(uint8 ItemIndex);

	UFUNCTION(Server, Reliable)
	void ServerRefund(uint8 ItemIndex);

	UFUNCTION(Client, Reliable)
	void ClientPurchaseResult(uint8 ItemIndex, ETacPurchaseResult Result);

	UPROPERTY(VisibleAnywhere, Category = "Team")
	TObjectPtr<UTacTeamViewComponent> TeamView;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	TWeakObjectPtr<AActor> ViewOverride;

	bool bMenuOpen = false;
	bool bMenuAllowsMovement = false;
	bool bCrouchToggled = false;
	bool bWalkToggled = false;

	/** Local time of death, for the short look at one's own body before switching to a team-mate. */
	double DeathTime = -1.0;
};
