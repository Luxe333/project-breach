#pragma once

#include "Core/TacTypes.h"
#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "TacMatchHUD.generated.h"

class ATacGameState;
class ATacPlayerController;
class UTacHudOverlay;
class UTacItemDefinition;
class UTacPauseMenu;
class UTacRoundReport;
class UTacScoreboard;
class UTacSupplyMenu;
struct FTacKillEvent;
struct FTacRoundResult;

/** What currently has the mouse. */
enum class ETacScreen : uint8
{
	None,
	Supply,
	Pause,
	Result
};

/**
 * Owns the interface of one local player during a match and decides which screen is open.
 * Gameplay raises events, this class translates them into widgets. Nothing in here changes the game.
 */
UCLASS()
class FPSGAMEUI_API ATacMatchHUD : public AHUD
{
	GENERATED_BODY()

public:
	ATacMatchHUD();

	virtual void Tick(float DeltaSeconds) override;

	void OpenScreen(ETacScreen Screen);
	void CloseScreen() { OpenScreen(ETacScreen::None); }
	ETacScreen GetScreen() const { return Screen; }

	/** Console: TacScreen supply | pause | settings | scores | none. Used by the screen tests and for screenshots. */
	UFUNCTION(Exec)
	void TacScreen(const FString& Name);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	ATacPlayerController* GetController() const;

	/** The game state arrives some time after the HUD on a client. */
	void BindMatch();
	bool CanSupply() const;

	//~ Controller events
	void HandleHit(ETacHitRegion Region, bool bKilled);
	void HandleCoins(int32 Coins, int32 Kills);
	void HandleDamage(const FVector& Origin, float Amount);
	void HandleAnnouncement(const FGameplayTag& Cue);
	void HandlePurchase(const UTacItemDefinition* Item, ETacPurchaseResult Result);
	void HandleSupplyKey(bool bPressed);
	void HandleScoreboardKey(bool bPressed);
	void HandlePauseKey(bool bPressed);

	//~ Match events
	void HandlePhase(ETacMatchPhase Phase);
	void HandleRoundResult(const FTacRoundResult& Result);
	void HandleKill(const FTacKillEvent& Event);

	UPROPERTY(Transient)
	TObjectPtr<UTacHudOverlay> Overlay;

	UPROPERTY(Transient)
	TObjectPtr<UTacSupplyMenu> Supply;

	UPROPERTY(Transient)
	TObjectPtr<UTacPauseMenu> Pause;

	UPROPERTY(Transient)
	TObjectPtr<UTacScoreboard> Scoreboard;

	UPROPERTY(Transient)
	TObjectPtr<UTacRoundReport> Report;

	TWeakObjectPtr<ATacGameState> BoundMatch;
	ETacScreen Screen = ETacScreen::None;
	bool bScoreboardHeld = false;
};
