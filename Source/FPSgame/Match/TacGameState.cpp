#include "Match/TacGameState.h"

#include "Core/TacContent.h"
#include "Data/TacMatchRules.h"
#include "Match/TacPlayerState.h"
#include "Net/UnrealNetwork.h"

ATacGameState::ATacGameState()
{
	// Clients time their shots and countdowns against the server clock, so keep it fresh.
	ServerWorldTimeSecondsUpdateFrequency = 0.1f;
	SetNetUpdateFrequency(30.f);
}

void ATacGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacGameState, Rules);
	DOREPLIFETIME(ATacGameState, Phase);
	DOREPLIFETIME(ATacGameState, PhaseStartTime);
	DOREPLIFETIME(ATacGameState, PhaseEndTime);
	DOREPLIFETIME(ATacGameState, RoundNumber);
	DOREPLIFETIME(ATacGameState, AttackingTeam);
	DOREPLIFETIME(ATacGameState, ScoreOne);
	DOREPLIFETIME(ATacGameState, ScoreTwo);
	DOREPLIFETIME(ATacGameState, MatchWinner);
	DOREPLIFETIME(ATacGameState, bPractice);
	DOREPLIFETIME(ATacGameState, Core);
	DOREPLIFETIME(ATacGameState, LastResult);
	DOREPLIFETIME(ATacGameState, History);
}

const UTacMatchRules& ATacGameState::GetRules() const
{
	return Rules ? *Rules : UTacContent::Get().GetDefaultRules();
}

float ATacGameState::GetPhaseTimeRemaining() const
{
	return PhaseEndTime > PhaseStartTime ? FMath::Max(0.f, PhaseEndTime - static_cast<float>(GetServerWorldTimeSeconds())) : 0.f;
}

float ATacGameState::GetPhaseTimeElapsed() const
{
	return FMath::Max(0.f, static_cast<float>(GetServerWorldTimeSeconds()) - PhaseStartTime);
}

int32 ATacGameState::GetScore(ETacTeam Team) const
{
	return Team == ETacTeam::One ? ScoreOne : (Team == ETacTeam::Two ? ScoreTwo : 0);
}

ETacSide ATacGameState::GetSideOf(ETacTeam Team) const
{
	if (!Tac::IsPlayingTeam(Team))
	{
		return ETacSide::None;
	}
	return Team == AttackingTeam ? ETacSide::Attack : ETacSide::Defense;
}

ETacTeam ATacGameState::GetTeamOnSide(ETacSide Side) const
{
	switch (Side)
	{
	case ETacSide::Attack:	return AttackingTeam;
	case ETacSide::Defense:	return Tac::OtherTeam(AttackingTeam);
	default:				return ETacTeam::None;
	}
}

bool ATacGameState::IsBuyPeriod() const
{
	return Phase == ETacMatchPhase::Staging || Phase == ETacMatchPhase::Warmup || bPractice || GetBuyTimeRemaining() > 0.f;
}

float ATacGameState::GetBuyTimeRemaining() const
{
	const UTacMatchRules& ActiveRules = GetRules();
	if (Phase == ETacMatchPhase::Staging)
	{
		return GetPhaseTimeRemaining() + ActiveRules.LateBuyTime;
	}
	return Phase == ETacMatchPhase::Live ? FMath::Max(0.f, ActiveRules.LateBuyTime - GetPhaseTimeElapsed()) : 0.f;
}

TArray<ATacPlayerState*> ATacGameState::GetTeamPlayers(ETacTeam Team) const
{
	TArray<ATacPlayerState*> Players;
	for (APlayerState* PlayerState : PlayerArray)
	{
		ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		if (Player && Player->GetTeam() == Team)
		{
			Players.Add(Player);
		}
	}
	Players.StableSort([](const ATacPlayerState& A, const ATacPlayerState& B) { return A.GetCombatScore() > B.GetCombatScore(); });
	return Players;
}

void ATacGameState::SetPhase(ETacMatchPhase NewPhase, float Duration)
{
	Phase = NewPhase;
	PhaseStartTime = static_cast<float>(GetServerWorldTimeSeconds());
	PhaseEndTime = PhaseStartTime + FMath::Max(0.f, Duration);
	ForceNetUpdate();
	OnRep_Phase();
}

void ATacGameState::SetRound(int32 InRoundNumber, ETacTeam InAttackingTeam)
{
	RoundNumber = InRoundNumber;
	AttackingTeam = InAttackingTeam;
}

void ATacGameState::SetScore(ETacTeam Team, int32 Score)
{
	if (Team == ETacTeam::One)
	{
		ScoreOne = Score;
	}
	else if (Team == ETacTeam::Two)
	{
		ScoreTwo = Score;
	}
}

void ATacGameState::SetCoreStatus(const FTacCoreStatus& Status)
{
	Core = Status;
	ForceNetUpdate();
}

void ATacGameState::SetRoundResult(const FTacRoundResult& Result)
{
	LastResult = Result;
	History.Add(Result);
	ForceNetUpdate();
	OnRep_LastResult();
}

void ATacGameState::ResetMatch()
{
	ScoreOne = 0;
	ScoreTwo = 0;
	RoundNumber = 0;
	MatchWinner = ETacTeam::None;
	Core = FTacCoreStatus();
	LastResult = FTacRoundResult();
	History.Reset();
}

void ATacGameState::MulticastKill_Implementation(const FTacKillEvent& Event)
{
	OnKill.Broadcast(Event);
}

void ATacGameState::OnRep_Phase()
{
	OnPhaseChanged.Broadcast(Phase);
}

void ATacGameState::OnRep_LastResult()
{
	if (LastResult.RoundNumber > 0)
	{
		OnRoundResult.Broadcast(LastResult);
	}
}
