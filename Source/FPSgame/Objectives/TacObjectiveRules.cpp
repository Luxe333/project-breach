#include "Objectives/TacObjectiveRules.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacContent.h"
#include "Core/TacGameplayTags.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FPSgame.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Objectives/TacBreachCore.h"
#include "Objectives/TacObjectiveSite.h"

FTacRoundOutcome UTacBreachRules::Decide(const FTacRoundSnapshot& Snapshot)
{
	// Objective results come first: they are final even if the last players die in the same instant.
	if (Snapshot.bCorePurged)
	{
		return { ETacSide::Defense, ETacRoundEndReason::BreachPurged };
	}
	if (Snapshot.bBreachCompleted)
	{
		return { ETacSide::Attack, ETacRoundEndReason::BreachCompleted };
	}

	const bool bAttackersOut = Snapshot.bAttackersPresent && Snapshot.AttackersAlive == 0;
	const bool bDefendersOut = Snapshot.bDefendersPresent && Snapshot.DefendersAlive == 0;

	if (Snapshot.bCoreSeated)
	{
		// The Core does the attackers' work. Eliminating them no longer saves the defenders, only a purge does.
		return bDefendersOut ? FTacRoundOutcome{ ETacSide::Attack, ETacRoundEndReason::DefendersEliminated } : FTacRoundOutcome();
	}

	// Nobody left and no Core seated: the attackers failed to do their job.
	if (bAttackersOut)
	{
		return { ETacSide::Defense, ETacRoundEndReason::AttackersEliminated };
	}
	if (bDefendersOut)
	{
		return { ETacSide::Attack, ETacRoundEndReason::DefendersEliminated };
	}
	if (Snapshot.bTimeExpired)
	{
		return { ETacSide::Defense, ETacRoundEndReason::TimeExpired };
	}
	return FTacRoundOutcome();
}

void UTacBreachRules::DescribeRound(FTacRoundSnapshot& Snapshot) const
{
	Snapshot.bCoreSeated = bSeated;
	Snapshot.bCorePurged = bPurged;
	Snapshot.bBreachCompleted = bCompleted;
}

void UTacBreachRules::OnRoundPrepared(ATacGameMode& GameMode)
{
	bSeated = false;
	bPurged = false;
	bCompleted = false;

	const UTacDeviceDefinition* CoreDefinition = UTacContent::Get().GetCatalog().BreachCore;
	if (!CoreDefinition)
	{
		UE_LOG(LogTacMatch, Warning, TEXT("The item catalog has no Breach Core, attackers cannot complete the objective"));
		return;
	}

	TArray<ATacCharacter*> Attackers;
	for (TActorIterator<ATacCharacter> It(GameMode.GetWorld()); It; ++It)
	{
		if (It->IsAlive() && It->GetSide() == ETacSide::Attack)
		{
			Attackers.Add(*It);
		}
	}
	if (Attackers.Num() > 0)
	{
		Attackers[FMath::RandRange(0, Attackers.Num() - 1)]->GetInventory()->GiveWeapon(CoreDefinition, 1, false);
	}
}

void UTacBreachRules::OnRoundCleanup(ATacGameMode& GameMode)
{
	for (TActorIterator<ATacBreachCore> It(GameMode.GetWorld()); It; ++It)
	{
		It->Destroy();
	}
	GameMode.GetTacGameState()->SetCoreStatus(FTacCoreStatus());
}

void UTacBreachRules::NotifyCoreSeated(ATacGameMode& GameMode, ATacCharacter& Character, ATacObjectiveSite& Site, ATacBreachCore& Core)
{
	bSeated = true;

	FTacCoreStatus Status;
	Status.State = ETacCoreState::Seated;
	Status.SiteId = Site.GetSiteId();
	Status.DetonationTime = Core.GetDetonationTime();
	GameMode.GetTacGameState()->SetCoreStatus(Status);

	GameMode.OnObjectiveSeated(Character);
}

void UTacBreachRules::NotifyCorePurged(ATacGameMode& GameMode, ATacCharacter& Character)
{
	if (bSeated && !bCompleted)
	{
		bPurged = true;
		FTacCoreStatus Status = GameMode.GetTacGameState()->GetCoreStatus();
		Status.State = ETacCoreState::Purged;
		GameMode.GetTacGameState()->SetCoreStatus(Status);
		GameMode.OnObjectivePurged(Character);
	}
}

void UTacBreachRules::NotifyBreachCompleted(ATacGameMode& GameMode)
{
	if (bSeated && !bPurged)
	{
		bCompleted = true;
		FTacCoreStatus Status = GameMode.GetTacGameState()->GetCoreStatus();
		Status.State = ETacCoreState::Detonated;
		GameMode.GetTacGameState()->SetCoreStatus(Status);
		GameMode.EvaluateRound();
	}
}
