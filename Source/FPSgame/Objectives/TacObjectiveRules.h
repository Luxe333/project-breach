#pragma once

#include "CoreMinimal.h"
#include "Core/TacTypes.h"
#include "UObject/Object.h"
#include "TacObjectiveRules.generated.h"

class ATacBreachCore;
class ATacCharacter;
class ATacGameMode;
class ATacObjectiveSite;

/** Everything a mode needs to know to decide a round. Plain data, so decisions can be unit tested. */
struct FTacRoundSnapshot
{
	int32 AttackersAlive = 0;
	int32 DefendersAlive = 0;
	/** Sides without any player cannot be eliminated (empty practice server). */
	bool bAttackersPresent = true;
	bool bDefendersPresent = true;
	bool bTimeExpired = false;
	bool bCoreSeated = false;
	bool bCorePurged = false;
	bool bBreachCompleted = false;
};

struct FTacRoundOutcome
{
	ETacSide Winner = ETacSide::None;
	ETacRoundEndReason Reason = ETacRoundEndReason::None;

	bool IsDecided() const { return Winner != ETacSide::None; }
};

/**
 * Objective logic of a game mode, separate from the match flow.
 *
 * ATacGameMode runs warm-up, rounds, sides, economy and scoring for any mode; this object supplies what the round is
 * about. A new mode is a new subclass (plus ITacInteractable actors), not a new game mode.
 */
UCLASS(Abstract, Blueprintable)
class FPSGAME_API UTacObjectiveRules : public UObject
{
	GENERATED_BODY()

public:
	/** Players are spawned and frozen. Hand out devices, reset sites. */
	virtual void OnRoundPrepared(ATacGameMode& GameMode) {}

	/** The round was decided or aborted. Remove everything that belongs to it. */
	virtual void OnRoundCleanup(ATacGameMode& GameMode) {}

	/** Fill in the objective part of the snapshot. */
	virtual void DescribeRound(FTacRoundSnapshot& Snapshot) const {}

	/** Decide the round, or return an undecided outcome to continue. */
	virtual FTacRoundOutcome Evaluate(const FTacRoundSnapshot& Snapshot) const { return FTacRoundOutcome(); }
};

/** Core Breach: attackers seat a device at one of two facilities, defenders prevent or purge it. */
UCLASS()
class FPSGAME_API UTacBreachRules : public UTacObjectiveRules
{
	GENERATED_BODY()

public:
	virtual void OnRoundPrepared(ATacGameMode& GameMode) override;
	virtual void OnRoundCleanup(ATacGameMode& GameMode) override;
	virtual void DescribeRound(FTacRoundSnapshot& Snapshot) const override;
	virtual FTacRoundOutcome Evaluate(const FTacRoundSnapshot& Snapshot) const override { return Decide(Snapshot); }

	/** The complete win condition table of the mode. */
	static FTacRoundOutcome Decide(const FTacRoundSnapshot& Snapshot);

	//~ Raised by the objective actors
	void NotifyCoreSeated(ATacGameMode& GameMode, ATacCharacter& Character, ATacObjectiveSite& Site, ATacBreachCore& Core);
	void NotifyCorePurged(ATacGameMode& GameMode, ATacCharacter& Character);
	void NotifyBreachCompleted(ATacGameMode& GameMode);

	bool IsCoreSeated() const { return bSeated; }

private:
	bool bSeated = false;
	bool bPurged = false;
	bool bCompleted = false;
};
