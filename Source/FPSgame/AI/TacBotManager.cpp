#include "AI/TacBotManager.h"

#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"

#include "AI/TacBotController.h"
#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Components/ArrowComponent.h"
#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FPSgame.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Objectives/TacObjectiveSite.h"

namespace
{
	// Call signs, not human names: nobody should mistake a bot for a player.
	const TCHAR* const BotNames[] = {
		TEXT("BOT Anchor"), TEXT("BOT Bollard"), TEXT("BOT Capstan"), TEXT("BOT Davit"), TEXT("BOT Eyelet"),
		TEXT("BOT Fender"), TEXT("BOT Gantry"), TEXT("BOT Halyard"), TEXT("BOT Jetty"), TEXT("BOT Keel"),
		TEXT("BOT Lanyard"), TEXT("BOT Mooring"), TEXT("BOT Pontoon"), TEXT("BOT Quay"), TEXT("BOT Rigger"),
		TEXT("BOT Sluice"), TEXT("BOT Trestle"), TEXT("BOT Winch")
	};
}

ATacTacticalPoint::ATacTacticalPoint()
{
	PrimaryActorTick.bCanEverTick = false;
	SetHidden(true);
	Arrow = CreateDefaultSubobject<UArrowComponent>(TEXT("Arrow"));
	RootComponent = Arrow;
}

UTacBotManager::UTacBotManager()
{
	PrimaryComponentTick.bCanEverTick = false;
}

ATacGameMode* UTacBotManager::GetGameMode() const
{
	return CastChecked<ATacGameMode>(GetOwner());
}

void UTacBotManager::SetSkillLevel(int32 Level)
{
	Skill = FTacBotSkill();
	if (Level <= 0)
	{
		Skill.ReactionTime = 0.6f;
		Skill.AimSpeed = 170.f;
		Skill.AimError = 5.5f;
		Skill.HeadshotChance = 0.1f;
		Skill.RecoilControl = 0.3f;
	}
	else if (Level >= 2)
	{
		Skill.ReactionTime = 0.24f;
		Skill.AimSpeed = 420.f;
		Skill.AimError = 1.8f;
		Skill.HeadshotChance = 0.45f;
		Skill.RecoilControl = 0.85f;
	}
}

void UTacBotManager::CacheMap()
{
	if (bMapCached)
	{
		return;
	}
	bMapCached = true;
	for (TActorIterator<ATacObjectiveSite> It(GetWorld()); It; ++It)
	{
		Sites.Add(*It);
	}
	for (TActorIterator<ATacTacticalPoint> It(GetWorld()); It; ++It)
	{
		Points.Add(*It);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Roster
// ---------------------------------------------------------------------------------------------------------------------

void UTacBotManager::BalanceTeams()
{
	if (!GetOwner()->HasActorBegunPlay() || GetWorld()->bIsTearingDown)
	{
		return;
	}
	CacheMap();
	const int32 MaxPerTeam = GetGameMode()->GetRules().PlayersPerTeam;
	const int32 Target = FMath::Min(FillTarget, MaxPerTeam);
	for (const ETacTeam Team : { ETacTeam::One, ETacTeam::Two })
	{
		while (GetGameMode()->CountPlayers(Team, false) > FMath::Max(Target, GetGameMode()->CountPlayers(Team, true)) && RemoveBot(Team))
		{
		}
		while (GetGameMode()->CountPlayers(Team, false) < Target)
		{
			const int32 Before = Bots.Num();
			AddBot(Team);
			if (Bots.Num() == Before)
			{
				break;
			}
		}
	}
}

void UTacBotManager::AddBot(ETacTeam Team)
{
	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ATacBotController* Bot = GetWorld()->SpawnActor<ATacBotController>(Params);
	ATacPlayerState* Player = Bot ? Bot->GetPlayerState<ATacPlayerState>() : nullptr;
	if (!Player)
	{
		return;
	}
	Player->SetPlayerName(BotNames[NextName++ % UE_ARRAY_COUNT(BotNames)]);
	Player->SetTeam(Team);
	Player->SetFunds(GetGameMode()->GetRules().Economy.StartingFunds);
	// Some bots carry finishes, so they turn up in matches and can be picked up from the floor.
	FRandomStream Random(FMath::Rand());
	Player->RandomizeCosmetics(Random, UTacContent::Get().GetCosmetics().BotSkinChance);
	Bots.Add(Bot);

	const ETacMatchPhase Phase = GetGameMode()->GetTacGameState()->GetPhase();
	if (Phase == ETacMatchPhase::Warmup)
	{
		GetGameMode()->SpawnPlayer(*Bot, nullptr);
	}
}

bool UTacBotManager::RemoveBot(ETacTeam Team)
{
	// Prefer one that is already out of the round, so nobody vanishes in front of other players.
	ATacBotController* Victim = nullptr;
	for (ATacBotController* Bot : GetBots(Team))
	{
		const ATacPlayerState* Player = Bot->GetPlayerState<ATacPlayerState>();
		if (!Victim || !Player->IsAliveInRound())
		{
			Victim = Bot;
		}
	}
	if (!Victim)
	{
		return false;
	}
	Bots.Remove(Victim);
	if (APawn* Pawn = Victim->GetPawn())
	{
		Victim->UnPossess();
		Pawn->Destroy();
	}
	// Leave the team right away: the player state itself is only removed at the end of the frame.
	Victim->GetPlayerState<ATacPlayerState>()->SetTeam(ETacTeam::None);
	Victim->Destroy();
	return true;
}

TArray<ATacBotController*> UTacBotManager::GetBots(ETacTeam Team) const
{
	TArray<ATacBotController*> Result;
	for (ATacBotController* Bot : Bots)
	{
		const ATacPlayerState* Player = IsValid(Bot) ? Bot->GetPlayerState<ATacPlayerState>() : nullptr;
		if (Player && Player->GetTeam() == Team)
		{
			Result.Add(Bot);
		}
	}
	return Result;
}

// ---------------------------------------------------------------------------------------------------------------------
// Round plan
// ---------------------------------------------------------------------------------------------------------------------

void UTacBotManager::OnRoundPrepared()
{
	CacheMap();
	Claims.Reset();
	Memories.Reset();
	AttackTarget = Sites.Num() > 0 ? Sites[FMath::RandRange(0, Sites.Num() - 1)].Get() : nullptr;

	const ATacGameState* State = GetGameMode()->GetTacGameState();
	const TArray<ATacBotController*> Defenders = GetBots(State->GetTeamOnSide(ETacSide::Defense));
	for (int32 Index = 0; Index < Defenders.Num() && Sites.Num() > 0; ++Index)
	{
		// Split evenly, the odd one goes to a random site.
		const bool bOdd = Index == Defenders.Num() - 1 && Defenders.Num() % 2 == 1;
		Defenders[Index]->SetAssignedSite(Sites[bOdd ? FMath::RandRange(0, Sites.Num() - 1) : Index % Sites.Num()]);
	}
	const TArray<ATacBotController*> Attackers = GetBots(State->GetTeamOnSide(ETacSide::Attack));
	for (ATacBotController* Attacker : Attackers)
	{
		Attacker->SetAssignedSite(AttackTarget.Get());
	}
	for (ATacBotController* Bot : Bots)
	{
		if (IsValid(Bot))
		{
			Bot->OnRoundPrepared();
		}
	}
	PlanLurkers(Attackers);
}

void UTacBotManager::PlanLurkers(const TArray<ATacBotController*>& Attackers)
{
	// Sometimes everybody goes together, more often one or two keep the other site honest.
	int32 Lurkers = Attackers.Num() >= 4 && Sites.Num() > 1 ? FMath::RandRange(0, 2) : 0;
	const int32 First = Attackers.Num() > 0 ? FMath::RandRange(0, Attackers.Num() - 1) : 0;
	for (int32 Index = 0; Index < Attackers.Num() && Lurkers > 0; ++Index)
	{
		ATacBotController& Bot = *Attackers[(First + Index) % Attackers.Num()];
		const ATacCharacter* Body = Bot.GetPawn<ATacCharacter>();
		const bool bCarriesCore = Body && Body->GetInventory()->FindInSlot(ETacEquipSlot::Device);
		const TObjectPtr<ATacObjectiveSite>* Other = Sites.FindByPredicate([this](const ATacObjectiveSite* Site) { return Site != AttackTarget.Get(); });
		if (!bCarriesCore && Other)
		{
			Bot.Lurk(**Other, FMath::FRandRange(50.f, 75.f));
			--Lurkers;
		}
	}
}

void UTacBotManager::OnRoundLive()
{
	for (ATacBotController* Bot : Bots)
	{
		if (IsValid(Bot))
		{
			Bot->OnRoundLive();
		}
	}
}

void UTacBotManager::OnCoreSeated(FName SiteId)
{
	Claims.Reset();
	for (ATacBotController* Bot : Bots)
	{
		if (IsValid(Bot))
		{
			Bot->SetAssignedSite(ATacObjectiveSite::FindById(GetWorld(), SiteId));
			Bot->OnCoreSeated();
		}
	}
}

void UTacBotManager::OnCharacterKilled(const ATacCharacter& Victim, const ATacPlayerState* Killer)
{
	for (TPair<ETacTeam, FTacTeamMemory>& Memory : Memories)
	{
		Memory.Value.Forget(&Victim);
	}

	// Team-mates learn roughly where it happened. Where the shot came from is known only to whoever saw the shooter,
	// and that is shared by ReportSighting.
	if (!Killer || Killer->GetTeam() == Victim.GetTeam())
	{
		return;
	}
	for (ATacBotController* Bot : GetBots(Victim.GetTeam()))
	{
		Bot->HearNoise(Victim.GetActorLocation(), true);
	}
}

void UTacBotManager::ReportNoise(const ATacCharacter& Source, float Radius)
{
	for (ATacBotController* Bot : GetBots(Tac::OtherTeam(Source.GetTeam())))
	{
		const APawn* Pawn = Bot->GetPawn();
		if (Pawn && FVector::DistSquared(Pawn->GetActorLocation(), Source.GetActorLocation()) < FMath::Square(Radius))
		{
			Bot->HearNoise(Source.GetActorLocation(), false);
		}
	}
}

void UTacBotManager::ReportSighting(ETacTeam SpottedBy, const ATacCharacter& Enemy)
{
	for (ATacBotController* Bot : GetBots(SpottedBy))
	{
		Bot->HearNoise(Enemy.GetActorLocation(), true);
	}
}

void UTacBotManager::NoteContact(ETacTeam SeenBy, const ATacCharacter& Enemy)
{
	const bool bNews = Memories.FindOrAdd(SeenBy).Note(&Enemy, Enemy.GetActorLocation(), GetWorld()->GetTimeSeconds());
	if (bNews && Enemy.GetSide() == ETacSide::Attack)
	{
		ConsiderRotations(SeenBy, Enemy.GetActorLocation());
	}
}

void UTacBotManager::ConsiderRotations(ETacTeam Defenders, const FVector& AttackerLocation)
{
	const FTacTeamMemory& Memory = Memories.FindOrAdd(Defenders);
	for (ATacObjectiveSite* Site : Sites)
	{
		if (FVector::DistSquared(Site->GetActorLocation(), AttackerLocation) > FMath::Square(2200.0))
		{
			continue;
		}
		// Only attackers the team has seen count. One alone may be a fake.
		const int32 Known = Memory.CountNear(Site->GetActorLocation(), 2500.0, GetWorld()->GetTimeSeconds());
		if (Known >= 2)
		{
			UE_LOG(LogTacBot, Verbose, TEXT("Defenders know of %d attackers at site %s"), Known, *Site->GetSiteId().ToString());
			for (ATacBotController* Defender : GetBots(Defenders))
			{
				Defender->ConsiderRotation(*Site);
			}
		}
	}
}

ATacTacticalPoint* UTacBotManager::ClaimPoint(ETacPointRole Role, FName SiteId, const ATacBotController& ClaimedBy)
{
	TArray<ATacTacticalPoint*> Free;
	for (ATacTacticalPoint* Point : Points)
	{
		if (!Point || Point->PointRole != Role || Point->SiteId != SiteId)
		{
			continue;
		}
		const TWeakObjectPtr<const ATacBotController>* Owner = Claims.Find(Point);
		const bool bTaken = Owner && Owner->IsValid() && Owner->Get() != &ClaimedBy && Owner->Get()->IsDeployed();
		if (!bTaken)
		{
			Free.Add(Point);
		}
	}
	if (Free.Num() == 0)
	{
		return FindRandomPoint(Role, SiteId);
	}
	ATacTacticalPoint* Chosen = Free[FMath::RandRange(0, Free.Num() - 1)];
	if (Role != ETacPointRole::Route)
	{
		Claims.Add(Chosen, &ClaimedBy);
	}
	return Chosen;
}

ATacTacticalPoint* UTacBotManager::FindRandomPoint(ETacPointRole Role, FName SiteId) const
{
	TArray<ATacTacticalPoint*> Matches;
	for (ATacTacticalPoint* Point : Points)
	{
		if (Point && Point->PointRole == Role && Point->SiteId == SiteId)
		{
			Matches.Add(Point);
		}
	}
	return Matches.Num() > 0 ? Matches[FMath::RandRange(0, Matches.Num() - 1)] : nullptr;
}

const ATacTacticalPoint* UTacBotManager::FindNearestPoint(ETacPointRole Role, FName SiteId, const FVector& Location, double MaxDistance) const
{
	const ATacTacticalPoint* Nearest = nullptr;
	double NearestSquared = FMath::Square(MaxDistance);
	for (const ATacTacticalPoint* Point : Points)
	{
		const double DistanceSquared = Point ? FVector::DistSquared(Point->GetActorLocation(), Location) : 0.0;
		if (Point && Point->PointRole == Role && Point->SiteId == SiteId && DistanceSquared < NearestSquared)
		{
			NearestSquared = DistanceSquared;
			Nearest = Point;
		}
	}
	return Nearest;
}
