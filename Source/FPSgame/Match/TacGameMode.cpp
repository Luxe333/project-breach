#include "Match/TacGameMode.h"

#include "AI/TacBotManager.h"
#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacTrainingDummy.h"
#include "Components/CapsuleComponent.h"
#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Core/TacGameplayTags.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Dom/JsonObject.h"
#include "Economy/TacEconomy.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/TacFireVolume.h"
#include "Equipment/TacPickup.h"
#include "Equipment/TacSmokeVolume.h"
#include "Equipment/TacThrownProjectile.h"
#include "FPSgame.h"
#include "GameFramework/WorldSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Match/TacGameState.h"
#include "Match/TacMatchFormat.h"
#include "Match/TacPlayerState.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Objectives/TacObjectiveRules.h"
#include "Player/TacPlayerController.h"
#include "Player/TacReplayController.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "TimerManager.h"

namespace
{
	constexpr float WarmupRespawnDelay = 2.5f;

	/** Damage that earns an assist. */
	constexpr float AssistDamage = 35.f;

	FString PhaseName(ETacMatchPhase Phase)
	{
		return StaticEnum<ETacMatchPhase>()->GetNameStringByValue(static_cast<int64>(Phase));
	}

	FString ReasonName(ETacRoundEndReason Reason)
	{
		return StaticEnum<ETacRoundEndReason>()->GetNameStringByValue(static_cast<int64>(Reason));
	}

	template <typename T>
	void DestroyAllActors(UWorld* World)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
			It->Destroy();
		}
	}
}

ATacTeamStart::ATacTeamStart(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	GetCapsuleComponent()->InitCapsuleSize(32.f, 90.f);
}

ATacGameMode::ATacGameMode()
{
	PrimaryActorTick.bCanEverTick = true;

	GameStateClass = ATacGameState::StaticClass();
	PlayerStateClass = ATacPlayerState::StaticClass();
	PlayerControllerClass = ATacPlayerController::StaticClass();
	ReplaySpectatorPlayerControllerClass = ATacReplayController::StaticClass();
	DefaultPawnClass = ATacCharacter::StaticClass();
	CharacterClass = ATacCharacter::StaticClass();
	ObjectiveRulesClass = UTacBreachRules::StaticClass();
	HUDClass = nullptr;		// Chosen by the client, see ATacPlayerController::BeginPlay.
	bUseSeamlessTravel = false;

	Economy = CreateDefaultSubobject<UTacEconomyComponent>(TEXT("Economy"));
	Bots = CreateDefaultSubobject<UTacBotManager>(TEXT("Bots"));
}

// ---------------------------------------------------------------------------------------------------------------------
// Setup and joining
// ---------------------------------------------------------------------------------------------------------------------

void ATacGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	Rules = RulesOverride ? RulesOverride.Get() : &UTacContent::Get().GetDefaultRules();
	const FString RulesName = UGameplayStatics::ParseOption(Options, TEXT("Rules"));
	if (!RulesName.IsEmpty() && FPackageName::IsValidObjectPath(TEXT("/Game/Tac/Data/Rules/") + RulesName + TEXT(".") + RulesName))
	{
		const FString Path = TEXT("/Game/Tac/Data/Rules/") + RulesName + TEXT(".") + RulesName;
		if (const UTacMatchRules* Loaded = LoadObject<UTacMatchRules>(nullptr, *Path))
		{
			Rules = Loaded;
		}
		else
		{
			UE_LOG(LogTacMatch, Warning, TEXT("Match rules '%s' not found, using the default"), *RulesName);
		}
	}

	Password = UGameplayStatics::ParseOption(Options, TEXT("Password"));
	bAutoStart = UGameplayStatics::GetIntOption(Options, TEXT("AutoStart"), 0) != 0;
	const FString TimeScaleOption = UGameplayStatics::ParseOption(Options, TEXT("TimeScale"));
	TimeScale = TimeScaleOption.IsEmpty() ? 1.f : FMath::Clamp(FCString::Atof(*TimeScaleOption), 0.1f, 10.f);
	bRecord = UGameplayStatics::GetIntOption(Options, TEXT("Record"), 0) != 0;
	Bots->SetFillTarget(UGameplayStatics::GetIntOption(Options, TEXT("Bots"), Rules->PlayersPerTeam));
	Bots->SetSkillLevel(UGameplayStatics::GetIntOption(Options, TEXT("BotSkill"), 1));

	ObjectiveRules = NewObject<UTacObjectiveRules>(this, ObjectiveRulesClass ? ObjectiveRulesClass.Get() : UTacBreachRules::StaticClass());
}

void ATacGameMode::InitGameState()
{
	Super::InitGameState();
	GetTacGameState()->SetRules(Rules);
}

void ATacGameMode::StartPlay()
{
	Super::StartPlay();
	if (TimeScale != 1.f)
	{
		GetWorldSettings()->SetTimeDilation(TimeScale);
	}
	if (GetTacGameState()->GetPhase() == ETacMatchPhase::WaitingForPlayers)
	{
		EnterPhase(ETacMatchPhase::WaitingForPlayers, 0.f);
		TryLeaveWaiting();
	}
}

ATacGameState* ATacGameMode::GetTacGameState() const
{
	return GetGameState<ATacGameState>();
}

const UTacMatchRules& ATacGameMode::GetRules() const
{
	return Rules ? *Rules : UTacContent::Get().GetDefaultRules();
}

void ATacGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (!ErrorMessage.IsEmpty())
	{
		return;
	}
	if (!Password.IsEmpty() && UGameplayStatics::ParseOption(Options, TEXT("Password")) != Password)
	{
		ErrorMessage = TEXT("Wrong lobby password");
		return;
	}
	const int32 Humans = CountPlayers(ETacTeam::One, true) + CountPlayers(ETacTeam::Two, true);
	if (Humans >= GetRules().PlayersPerTeam * 2)
	{
		ErrorMessage = TEXT("Server full");
	}
}

int32 ATacGameMode::CountPlayers(ETacTeam Team, bool bHumansOnly) const
{
	int32 Count = 0;
	if (const ATacGameState* State = GetTacGameState())
	{
		for (const APlayerState* PlayerState : State->PlayerArray)
		{
			const ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
			Count += Player && Player->GetTeam() == Team && !(bHumansOnly && Player->IsABot()) ? 1 : 0;
		}
	}
	return Count;
}

ETacTeam ATacGameMode::ChooseTeam(bool bForHuman) const
{
	const int32 One = CountPlayers(ETacTeam::One, bForHuman);
	const int32 Two = CountPlayers(ETacTeam::Two, bForHuman);
	if (One != Two)
	{
		return One < Two ? ETacTeam::One : ETacTeam::Two;
	}
	// Equal sizes: help the side that is behind.
	const ATacGameState* State = GetTacGameState();
	return State->GetScore(ETacTeam::Two) < State->GetScore(ETacTeam::One) ? ETacTeam::Two : ETacTeam::One;
}

bool ATacGameMode::RequestTeam(AController& Controller, ETacTeam Team)
{
	ATacPlayerState* Player = Controller.GetPlayerState<ATacPlayerState>();
	if (!Player || Player->GetTeam() == Team)
	{
		return false;
	}
	if (Tac::IsPlayingTeam(Team))
	{
		// Never allow a switch that leaves the teams more than one human apart.
		const int32 TargetSize = CountPlayers(Team, true) + 1;
		const int32 OtherSize = CountPlayers(Tac::OtherTeam(Team), true) - (Player->GetTeam() == Tac::OtherTeam(Team) ? 1 : 0);
		if (TargetSize > GetRules().PlayersPerTeam || TargetSize - OtherSize > 1)
		{
			return false;
		}
	}

	if (ATacCharacter* Character = Cast<ATacCharacter>(Controller.GetPawn()))
	{
		Controller.UnPossess();
		Character->Destroy();
	}
	Survivors.Remove(&Controller);
	Player->SetAliveInRound(false);
	Player->SetTeam(Team);
	Bots->BalanceTeams();

	if (Tac::IsPlayingTeam(Team) && AllowsRespawn())
	{
		SpawnPlayer(Controller, nullptr);
	}
	EvaluateRound();
	return true;
}

void ATacGameMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
	ATacPlayerState* Player = NewPlayer ? NewPlayer->GetPlayerState<ATacPlayerState>() : nullptr;
	if (!Player)
	{
		return;
	}

	Player->SetTeam(ChooseTeam(true));
	Player->SetFunds(GetRules().Economy.StartingFunds);
	Bots->BalanceTeams();
	UE_LOG(LogTacMatch, Log, TEXT("%s joined team %d"), *Player->GetPlayerName(), Tac::TeamIndex(Player->GetTeam()) + 1);

	if (!HasActorBegunPlay())
	{
		return;		// The local player of a standalone game logs in before play begins; StartPlay spawns everyone.
	}
	TryLeaveWaiting();
	if (!NewPlayer->GetPawn() && (AllowsRespawn() || GetTacGameState()->GetPhase() == ETacMatchPhase::Staging))
	{
		SpawnPlayer(*NewPlayer, nullptr);
	}
}

void ATacGameMode::ChangeName(AController* Controller, const FString& NewName, bool bNameChange)
{
	constexpr int32 MaxNameLength = 20;
	APlayerState* Player = Controller ? Controller->PlayerState.Get() : nullptr;
	if (!Player)
	{
		return;
	}
	FString Clean;
	for (const TCHAR Letter : NewName)
	{
		Clean.AppendChar(FChar::IsControl(Letter) ? TEXT(' ') : Letter);
	}
	Clean = Clean.TrimStartAndEnd().Left(MaxNameLength);
	// The bot prefix is reserved, so nobody can pose as one.
	if (Clean.IsEmpty() || Clean.StartsWith(TEXT("BOT ")))
	{
		Clean = TEXT("Player");
	}

	const auto IsTaken = [this, Player](const FString& Name)
	{
		return GameState->PlayerArray.ContainsByPredicate([&Name, Player](const APlayerState* Other) { return Other && Other != Player && Other->GetPlayerName() == Name; });
	};
	FString Unique = Clean;
	for (int32 Number = 2; IsTaken(Unique); ++Number)
	{
		Unique = FString::Printf(TEXT("%s %d"), *Clean, Number);
	}
	Super::ChangeName(Controller, Unique, bNameChange);
}

void ATacGameMode::Logout(AController* Exiting)
{
	if (ATacCharacter* Character = Exiting ? Cast<ATacCharacter>(Exiting->GetPawn()) : nullptr)
	{
		if (Character->IsAlive())
		{
			// Whatever the player carried stays in the round, above all the Core.
			Character->GetInventory()->DropEverything();
		}
	}
	if (ATacPlayerState* Player = Exiting ? Exiting->GetPlayerState<ATacPlayerState>() : nullptr)
	{
		Player->SetAliveInRound(false);
		Player->SetTeam(ETacTeam::None);
	}
	Survivors.Remove(Exiting);
	Super::Logout(Exiting);

	if (!GetWorld()->bIsTearingDown)
	{
		EvaluateRound();
	}
}

bool ATacGameMode::AllowsRespawn() const
{
	const ETacMatchPhase Phase = GetTacGameState()->GetPhase();
	return Phase == ETacMatchPhase::Warmup || Phase == ETacMatchPhase::WaitingForPlayers;
}

AActor* ATacGameMode::TakeStart(ETacSide Side)
{
	for (int32 Attempt = 0; Attempt < 2; ++Attempt)
	{
		TArray<int32> Candidates;
		for (int32 Index = 0; Index < FreeStarts.Num(); ++Index)
		{
			if (FreeStarts[Index] && FreeStarts[Index]->Side == Side)
			{
				Candidates.Add(Index);
			}
		}
		if (Candidates.Num() > 0)
		{
			const int32 Chosen = Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
			AActor* Start = FreeStarts[Chosen];
			FreeStarts.RemoveAtSwap(Chosen);
			return Start;
		}
		// All used (or first call): start over.
		for (TActorIterator<ATacTeamStart> It(GetWorld()); It; ++It)
		{
			if (It->Side == Side)
			{
				FreeStarts.Add(*It);
			}
		}
	}
	TActorIterator<APlayerStart> Any(GetWorld());
	return Any ? *Any : nullptr;
}

void ATacGameMode::SpawnPlayer(AController& Controller, const FTacLoadout* Loadout)
{
	ATacPlayerState* Player = Controller.GetPlayerState<ATacPlayerState>();
	if (!Player || !Tac::IsPlayingTeam(Player->GetTeam()))
	{
		return;
	}
	if (APawn* OldPawn = Controller.GetPawn())
	{
		Controller.UnPossess();
		OldPawn->Destroy();
	}

	const AActor* Start = TakeStart(Player->GetSide());
	const FTransform Transform = Start ? FTransform(FRotator(0., Start->GetActorRotation().Yaw, 0.), Start->GetActorLocation()) : FTransform(FVector(0., 0., 200.));
	ATacCharacter* Character = GetWorld()->SpawnActorDeferred<ATacCharacter>(CharacterClass, Transform, &Controller, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	Character->InitializeTeam(Player->GetTeam(), Player->GetSide());
	Character->FinishSpawning(Transform);

	Controller.Possess(Character);
	Controller.ClientSetRotation(Transform.Rotator(), true);

	UTacInventoryComponent* Inventory = Character->GetInventory();
	if (Loadout)
	{
		Inventory->ApplyLoadout(*Loadout);
	}
	if (!Inventory->FindInSlot(ETacEquipSlot::Sidearm))
	{
		Inventory->GiveWeapon(UTacContent::Get().GetCatalog().StartingSidearm, 1, false);
	}
	if (!Inventory->FindInSlot(ETacEquipSlot::Melee))
	{
		Inventory->GiveWeapon(UTacContent::Get().GetCatalog().StartingMelee, 1, false);
	}
	Inventory->EquipBest();
	Player->SetAliveInRound(true);
}

void ATacGameMode::RespawnDuringWarmup(TWeakObjectPtr<AController> Controller)
{
	if (Controller.IsValid() && AllowsRespawn())
	{
		SpawnPlayer(*Controller, nullptr);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Phases
// ---------------------------------------------------------------------------------------------------------------------

void ATacGameMode::EnterPhase(ETacMatchPhase Phase, float Duration)
{
	PhaseDeadline = GetWorld()->GetTimeSeconds() + Duration;
	// The breach countdown belongs to the Core actor; the phase only displays it.
	bPhaseTimed = Duration > 0.f && Phase != ETacMatchPhase::Breach;
	GetTacGameState()->SetPhase(Phase, Duration);
	UE_LOG(LogTacMatch, Log, TEXT("Phase %s (%.1fs)"), *PhaseName(Phase), Duration);
}

void ATacGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bPhaseTimed && GetWorld()->GetTimeSeconds() >= PhaseDeadline)
	{
		bPhaseTimed = false;
		OnPhaseExpired();
	}
}

void ATacGameMode::OnPhaseExpired()
{
	switch (GetTacGameState()->GetPhase())
	{
	case ETacMatchPhase::Warmup:
		StartMatch();
		break;
	case ETacMatchPhase::Staging:
		GoLive();
		break;
	case ETacMatchPhase::Live:
		bRoundTimeExpired = true;
		EvaluateRound();
		break;
	case ETacMatchPhase::Debrief:
		FinishDebrief();
		break;
	case ETacMatchPhase::Halftime:
		PrepareRound();
		break;
	case ETacMatchPhase::MatchOver:
		RestartMatch();
		break;
	default:
		break;
	}
}

void ATacGameMode::TryLeaveWaiting()
{
	const int32 Humans = CountPlayers(ETacTeam::One, true) + CountPlayers(ETacTeam::Two, true);
	if (GetTacGameState()->GetPhase() != ETacMatchPhase::WaitingForPlayers || GetTacGameState()->IsPractice()
		|| (Humans == 0 && !bAutoStart) || !HasActorBegunPlay())
	{
		return;
	}
	Bots->BalanceTeams();
	if (GetRules().WarmupTime <= 0.f)
	{
		StartMatch();
		return;
	}
	EnterPhase(ETacMatchPhase::Warmup, GetRules().WarmupTime);
	for (APlayerState* PlayerState : TArray<TObjectPtr<APlayerState>>(GetTacGameState()->PlayerArray))
	{
		if (AController* Controller = PlayerState->GetOwningController(); Controller && !Controller->GetPawn())
		{
			SpawnPlayer(*Controller, nullptr);
		}
	}
}

void ATacGameMode::StartMatch()
{
	StartRecording();
	GetTacGameState()->ResetMatch();
	for (APlayerState* PlayerState : GetTacGameState()->PlayerArray)
	{
		if (ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState))
		{
			Player->ResetMatchStats();
		}
	}
	Survivors.Reset();
	GetTacGameState()->SetRound(0, TacMatchFormat::GetAttackers(GetRules(), 1));
	Economy->ResetFunds(GetRules().Economy.StartingFunds);
	UE_LOG(LogTacMatch, Log, TEXT("Match started: first to %d, %d rounds per half"), GetRules().RoundsToWin, GetRules().RoundsPerHalf);

	// Nothing from warm-up carries over, so nobody counts as a survivor of a previous round.
	for (APlayerState* PlayerState : GetTacGameState()->PlayerArray)
	{
		if (ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState))
		{
			Player->SetAliveInRound(false);
		}
	}
	PrepareRound();
}

void ATacGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopRecording();
	Super::EndPlay(EndPlayReason);
}

void ATacGameMode::StartRecording()
{
	if (!bRecord || bRecording)
	{
		return;
	}
	// Replays use the regular replication stream, so whatever is kept from clients is kept out of the file as well.
	const FString Name = FString::Printf(TEXT("Match_%s"), *FDateTime::Now().ToString());
	GetGameInstance()->StartRecordingReplay(Name, Name);
	bRecording = true;
	UE_LOG(LogTacMatch, Log, TEXT("Recording replay %s"), *Name);
}

void ATacGameMode::StopRecording()
{
	if (bRecording)
	{
		bRecording = false;
		GetGameInstance()->StopRecordingReplay();
	}
}

void ATacGameMode::RestartMatch()
{
	StopRecording();
	CleanupWorld();
	ObjectiveRules->OnRoundCleanup(*this);
	GetTacGameState()->ResetMatch();
	EnterPhase(ETacMatchPhase::WaitingForPlayers, 0.f);
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		if (AController* Controller = It->GetController())
		{
			Controller->UnPossess();
			It->Destroy();
		}
	}
	TryLeaveWaiting();
}

void ATacGameMode::CleanupWorld()
{
	UWorld* World = GetWorld();
	DestroyAllActors<ATacPickup>(World);
	DestroyAllActors<ATacThrownProjectile>(World);
	DestroyAllActors<ATacSmokeVolume>(World);
	DestroyAllActors<ATacFireVolume>(World);
	for (TActorIterator<ATacCharacter> It(World); It; ++It)
	{
		if (!It->GetController() && !It->IsA<ATacTrainingDummy>())
		{
			It->Destroy();	// Abandoned bodies.
		}
	}
}

void ATacGameMode::PrepareRound()
{
	ATacGameState* State = GetTacGameState();
	const int32 Round = State->GetRoundNumber() + 1;

	// Survivors keep their equipment. The dead and everybody after a side swap start from the standard sidearm.
	for (APlayerState* PlayerState : State->PlayerArray)
	{
		const ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		const ATacCharacter* Character = Player ? Player->GetTacCharacter() : nullptr;
		if (Character && Character->IsAlive() && Player->IsAliveInRound())
		{
			Survivors.Add(Player->GetOwningController(), Character->GetInventory()->CaptureLoadout());
		}
	}

	ObjectiveRules->OnRoundCleanup(*this);
	CleanupWorld();

	State->SetRound(Round, TacMatchFormat::GetAttackers(GetRules(), Round));
	bRoundTimeExpired = false;
	ObjectiveHero = nullptr;
	FreeStarts.Reset();
	Bots->BalanceTeams();
	Economy->BeginRound();

	// Enter the phase first: characters spawn rooted and the buy menu is already open.
	EnterPhase(ETacMatchPhase::Staging, GetRules().StagingTime);

	for (APlayerState* PlayerState : TArray<TObjectPtr<APlayerState>>(State->PlayerArray))
	{
		ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		AController* Controller = Player ? Player->GetOwningController() : nullptr;
		if (Player)
		{
			Player->bPlayedRound = false;
		}
		if (Controller && Tac::IsPlayingTeam(Player->GetTeam()))
		{
			Player->RoundKills = 0;
			Player->RoundDamage = 0.f;
			Player->bPlayedRound = true;
			SpawnPlayer(*Controller, Survivors.Find(Controller));
		}
	}
	Survivors.Reset();

	ObjectiveRules->OnRoundPrepared(*this);
	Bots->OnRoundPrepared();
	UE_LOG(LogTacMatch, Log, TEXT("Round %d: team %d attacks, score %d-%d"), Round, Tac::TeamIndex(State->GetAttackingTeam()) + 1,
		State->GetScore(ETacTeam::One), State->GetScore(ETacTeam::Two));
}

void ATacGameMode::GoLive()
{
	EnterPhase(ETacMatchPhase::Live, GetRules().RoundTime);
	AnnounceToAll(TacTags::Announce_RoundStart);
	Bots->OnRoundLive();
	EvaluateRound();	// A team may have left during staging.
}

void ATacGameMode::EvaluateRound()
{
	const ATacGameState* State = GetTacGameState();
	if (!State || !Tac::IsRoundActive(State->GetPhase()) || State->IsPractice())
	{
		return;
	}

	FTacRoundSnapshot Snapshot;
	Snapshot.bAttackersPresent = CountPlayers(State->GetTeamOnSide(ETacSide::Attack), false) > 0;
	Snapshot.bDefendersPresent = CountPlayers(State->GetTeamOnSide(ETacSide::Defense), false) > 0;
	for (const APlayerState* PlayerState : State->PlayerArray)
	{
		const ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		if (Player && Player->IsAliveInRound())
		{
			const ETacSide Side = State->GetSideOf(Player->GetTeam());
			Snapshot.AttackersAlive += Side == ETacSide::Attack ? 1 : 0;
			Snapshot.DefendersAlive += Side == ETacSide::Defense ? 1 : 0;
		}
	}
	Snapshot.bTimeExpired = bRoundTimeExpired;
	ObjectiveRules->DescribeRound(Snapshot);

	const FTacRoundOutcome Outcome = ObjectiveRules->Evaluate(Snapshot);
	if (Outcome.IsDecided())
	{
		EndRound(Outcome);
	}
}

void ATacGameMode::EndRound(const FTacRoundOutcome& Outcome)
{
	ATacGameState* State = GetTacGameState();
	const ETacTeam Winner = State->GetTeamOnSide(Outcome.Winner);
	const bool bCoreWasSeated = State->GetCoreStatus().State != ETacCoreState::Inactive;

	State->SetScore(Winner, State->GetScore(Winner) + 1);
	Economy->CloseBuyPeriod();
	Economy->PayRoundIncome(Winner, Outcome.Reason, bCoreWasSeated);

	FTacRoundResult Result;
	Result.RoundNumber = State->GetRoundNumber();
	Result.WinningTeam = Winner;
	Result.WinningSide = Outcome.Winner;
	Result.Reason = Outcome.Reason;
	UpdateStandout(Result);
	State->SetRoundResult(Result);
	AwardRoundCoins();

	UE_LOG(LogTacMatch, Log, TEXT("Round %d won by team %d (%s), score %d-%d"), Result.RoundNumber, Tac::TeamIndex(Winner) + 1,
		*ReasonName(Outcome.Reason), State->GetScore(ETacTeam::One), State->GetScore(ETacTeam::Two));

	EnterPhase(ETacMatchPhase::Debrief, GetRules().DebriefTime);
	AnnounceToSide(Outcome.Winner, TacTags::Announce_RoundWon);
	AnnounceToSide(Tac::OtherSide(Outcome.Winner), TacTags::Announce_RoundLost);
}

void ATacGameMode::AwardRoundCoins() const
{
	// Everybody who played the round from its start, by eliminations. Bots have no locker to fill.
	const UTacCosmeticsCatalog& Cosmetics = UTacContent::Get().GetCosmetics();
	for (APlayerState* PlayerState : GetTacGameState()->PlayerArray)
	{
		const ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		ATacPlayerController* Controller = Player ? Cast<ATacPlayerController>(Player->GetOwningController()) : nullptr;
		if (Controller && Player->bPlayedRound && Tac::IsPlayingTeam(Player->GetTeam()))
		{
			const int32 Coins = Cosmetics.ComputeRoundCoins(Player->RoundKills);
			Controller->ClientRoundCoins(static_cast<uint8>(FMath::Clamp(Coins, 0, 255)), static_cast<uint8>(FMath::Clamp(Player->RoundKills, 0, 255)));
			UE_LOG(LogTacEconomy, Log, TEXT("%s earns %d coins (%d eliminations)"), *Player->GetPlayerName(), Coins, Player->RoundKills);
		}
	}
}

void ATacGameMode::UpdateStandout(FTacRoundResult& Result) const
{
	// Finishing the objective decides it; otherwise the winner with the most eliminations, then the most damage.
	if (ObjectiveHero.IsValid() && ObjectiveHero->GetTeam() == Result.WinningTeam
		&& (Result.Reason == ETacRoundEndReason::BreachCompleted || Result.Reason == ETacRoundEndReason::BreachPurged))
	{
		Result.Standout = ObjectiveHero.Get();
		Result.bStandoutForObjective = true;
	}
	else
	{
		for (ATacPlayerState* Player : GetTacGameState()->GetTeamPlayers(Result.WinningTeam))
		{
			const ATacPlayerState* Best = Result.Standout;
			if (!Best || Player->RoundKills > Best->RoundKills || (Player->RoundKills == Best->RoundKills && Player->RoundDamage > Best->RoundDamage))
			{
				Result.Standout = Player;
			}
		}
	}
	if (Result.Standout)
	{
		Result.Standout->EditStats().Standouts++;
	}
}

void ATacGameMode::FinishDebrief()
{
	const ATacGameState* State = GetTacGameState();
	const TacMatchFormat::FDecision Decision = TacMatchFormat::Decide(GetRules(), State->GetRoundNumber(),
		State->GetScore(ETacTeam::One), State->GetScore(ETacTeam::Two));

	if (Decision.Next == TacMatchFormat::ENextStep::MatchOver)
	{
		FinishMatch(Decision.Winner);
		return;
	}

	const bool bFreshStart = Decision.Next == TacMatchFormat::ENextStep::SwapSides || Decision.bStartsOvertime;
	if (!bFreshStart)
	{
		PrepareRound();
		return;
	}

	const bool bOvertime = TacMatchFormat::IsOvertime(GetRules(), State->GetRoundNumber() + 1);
	Economy->ResetFunds(bOvertime ? GetRules().Economy.OvertimeFunds : GetRules().Economy.StartingFunds);
	for (APlayerState* PlayerState : State->PlayerArray)
	{
		if (ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState))
		{
			Player->SetAliveInRound(false);		// Equipment does not survive a side swap.
		}
	}
	EnterPhase(ETacMatchPhase::Halftime, GetRules().HalftimeTime);
	AnnounceToAll(TacTags::Announce_Halftime);
}

void ATacGameMode::FinishMatch(ETacTeam Winner)
{
	ATacGameState* State = GetTacGameState();
	State->SetMatchWinner(Winner);
	EnterPhase(ETacMatchPhase::MatchOver, GetRules().MatchOverTime);
	if (Winner != ETacTeam::None)
	{
		AnnounceToSide(State->GetSideOf(Winner), TacTags::Announce_MatchWon);
		AnnounceToSide(Tac::OtherSide(State->GetSideOf(Winner)), TacTags::Announce_MatchLost);
	}
	UE_LOG(LogTacMatch, Log, TEXT("MATCH OVER: winner team %d, score %d-%d after %d rounds"),
		Winner == ETacTeam::None ? 0 : Tac::TeamIndex(Winner) + 1, State->GetScore(ETacTeam::One), State->GetScore(ETacTeam::Two), State->GetRoundNumber());
	WriteMatchReport();
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ATacPlayerController* Controller = Cast<ATacPlayerController>(It->Get()))
		{
			Controller->ClientMatchFinished();
		}
	}
}

void ATacGameMode::WriteMatchReport() const
{
	// A plain JSON record of the authoritative result. A backend can ingest it later; until then it is the match history
	// of a dedicated server and the evidence automated soak tests check.
	const ATacGameState* State = GetTacGameState();
	const TSharedRef<FJsonObject> Report = MakeShared<FJsonObject>();
	Report->SetStringField(TEXT("finishedUtc"), FDateTime::UtcNow().ToIso8601());
	Report->SetStringField(TEXT("map"), GetWorld()->GetMapName());
	Report->SetStringField(TEXT("rules"), GetRules().GetName());
	Report->SetNumberField(TEXT("scoreOne"), State->GetScore(ETacTeam::One));
	Report->SetNumberField(TEXT("scoreTwo"), State->GetScore(ETacTeam::Two));

	TArray<TSharedPtr<FJsonValue>> Rounds;
	for (const FTacRoundResult& Round : State->GetHistory())
	{
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetNumberField(TEXT("round"), Round.RoundNumber);
		Entry->SetNumberField(TEXT("winner"), Tac::TeamIndex(Round.WinningTeam) + 1);
		Entry->SetStringField(TEXT("side"), Round.WinningSide == ETacSide::Attack ? TEXT("Attack") : TEXT("Defense"));
		Entry->SetStringField(TEXT("reason"), ReasonName(Round.Reason));
		Rounds.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Report->SetArrayField(TEXT("rounds"), Rounds);

	TArray<TSharedPtr<FJsonValue>> Players;
	for (const APlayerState* PlayerState : State->PlayerArray)
	{
		const ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		if (!Player || !Tac::IsPlayingTeam(Player->GetTeam()))
		{
			continue;
		}
		const FTacCombatStats& Stats = Player->GetStats();
		const TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
		Entry->SetStringField(TEXT("name"), Player->GetPlayerName());
		Entry->SetBoolField(TEXT("bot"), Player->IsABot());
		Entry->SetNumberField(TEXT("team"), Tac::TeamIndex(Player->GetTeam()) + 1);
		Entry->SetNumberField(TEXT("kills"), Stats.Kills);
		Entry->SetNumberField(TEXT("deaths"), Stats.Deaths);
		Entry->SetNumberField(TEXT("assists"), Stats.Assists);
		Entry->SetNumberField(TEXT("damage"), Stats.Damage);
		Entry->SetNumberField(TEXT("objectives"), Stats.Objectives);
		Players.Add(MakeShared<FJsonValueObject>(Entry));
	}
	Report->SetArrayField(TEXT("players"), Players);

	FString Text;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	FJsonSerializer::Serialize(Report, Writer);
	const FString File = FPaths::ProjectSavedDir() / TEXT("MatchReports") / FString::Printf(TEXT("Match_%s.json"), *FDateTime::Now().ToString());
	FFileHelper::SaveStringToFile(Text, *File);
}

// ---------------------------------------------------------------------------------------------------------------------
// Gameplay events
// ---------------------------------------------------------------------------------------------------------------------

float ATacGameMode::GetDamageScale(const ATacCharacter& Victim, const FTacDamageInfo& Info) const
{
	const ETacMatchPhase Phase = GetTacGameState()->GetPhase();
	if (Phase == ETacMatchPhase::Staging || Phase == ETacMatchPhase::Halftime || Phase == ETacMatchPhase::MatchOver)
	{
		return 0.f;
	}
	if (Info.bEnvironmental)
	{
		return 1.f;
	}
	if (Phase == ETacMatchPhase::Debrief)
	{
		return 0.f;		// The round is decided, the shooting is over.
	}

	const ATacPlayerState* Attacker = Info.Instigator ? Info.Instigator->GetPlayerState<ATacPlayerState>() : nullptr;
	const bool bSelf = Info.Instigator && Info.Instigator == Victim.GetController();
	if (Attacker && !bSelf && Attacker->GetTeam() == Victim.GetTeam())
	{
		return AllowsRespawn() ? 0.f : GetRules().FriendlyFireScale;
	}
	return 1.f;
}

void ATacGameMode::OnCharacterKilled(ATacCharacter& Victim, const FTacDamageInfo& Info)
{
	ATacGameState* State = GetTacGameState();
	ATacPlayerState* VictimPlayer = Victim.GetPlayerState<ATacPlayerState>();
	ATacPlayerState* Killer = Info.Instigator ? Info.Instigator->GetPlayerState<ATacPlayerState>() : nullptr;
	const bool bCounts = Tac::IsRoundActive(State->GetPhase());
	const bool bEnemyKill = Killer && VictimPlayer && Killer != VictimPlayer && Killer->GetTeam() != Victim.GetTeam();

	// The best other contributor gets the assist.
	ATacPlayerState* Assister = nullptr;
	float BestDamage = AssistDamage;
	for (const TPair<TWeakObjectPtr<AController>, float>& Entry : Victim.GetHealth()->GetDamageLog())
	{
		ATacPlayerState* Contributor = Entry.Key.IsValid() ? Entry.Key->GetPlayerState<ATacPlayerState>() : nullptr;
		if (Contributor && Contributor != Killer && Contributor != VictimPlayer && Contributor->GetTeam() != Victim.GetTeam() && Entry.Value >= BestDamage)
		{
			Assister = Contributor;
			BestDamage = Entry.Value;
		}
	}

	if (VictimPlayer)
	{
		VictimPlayer->SetAliveInRound(false);
		VictimPlayer->EditStats().Deaths += bCounts ? 1 : 0;
	}
	if (bCounts && Killer && Killer != VictimPlayer)
	{
		if (bEnemyKill)
		{
			FTacCombatStats& Stats = Killer->EditStats();
			Stats.Kills++;
			Stats.HeadshotKills += Info.Region == ETacHitRegion::Head ? 1 : 0;
			Killer->RoundKills++;
			Economy->AwardElimination(*Killer, Info.Source);
		}
		else if (VictimPlayer)
		{
			Killer->EditStats().Kills--;
			Economy->PenalizeTeamKill(*Killer);
		}
	}
	if (bCounts && Assister)
	{
		Assister->EditStats().Assists++;
		Economy->AwardAssist(*Assister);
	}

	FTacKillEvent Event;
	Event.Killer = Killer;
	Event.Assister = Assister;
	Event.Victim = VictimPlayer;
	Event.Item = Info.Source;
	Event.bHeadshot = Info.Region == ETacHitRegion::Head;
	Event.bThroughWall = Info.bThroughWall;
	Event.bThroughSmoke = Info.bThroughSmoke;
	if (VictimPlayer)
	{
		State->MulticastKill(Event);
	}
	UE_LOG(LogTacMatch, Verbose, TEXT("%s eliminated %s with %s"), *GetNameSafe(Killer), *GetNameSafe(VictimPlayer), *GetNameSafe(Info.Source));

	Bots->OnCharacterKilled(Victim, Killer);

	if (AllowsRespawn() && Victim.GetController())
	{
		FTimerHandle Timer;
		GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateUObject(this, &ATacGameMode::RespawnDuringWarmup,
			TWeakObjectPtr<AController>(Victim.GetController())), WarmupRespawnDelay, false);
	}
	EvaluateRound();
}

void ATacGameMode::OnObjectiveSeated(ATacCharacter& Character)
{
	if (ATacPlayerState* Player = Character.GetPlayerState<ATacPlayerState>())
	{
		Player->EditStats().Objectives++;
		Economy->AwardObjective(*Player, GetRules().Economy.SeatCoreReward);
		ObjectiveHero = Player;
	}
	const FTacCoreStatus& Core = GetTacGameState()->GetCoreStatus();
	EnterPhase(ETacMatchPhase::Breach, FMath::Max(0.1f, Core.DetonationTime - static_cast<float>(GetWorld()->GetTimeSeconds())));
	AnnounceToAll(TacTags::Announce_CoreSeated);
	Bots->OnCoreSeated(Core.SiteId);
	EvaluateRound();
}

void ATacGameMode::OnObjectivePurged(ATacCharacter& Character)
{
	if (ATacPlayerState* Player = Character.GetPlayerState<ATacPlayerState>())
	{
		Player->EditStats().Objectives++;
		Economy->AwardObjective(*Player, GetRules().Economy.PurgeCoreReward);
		ObjectiveHero = Player;
	}
	AnnounceToAll(TacTags::Announce_CorePurged);
	EvaluateRound();
}

void ATacGameMode::AnnounceToAll(const FGameplayTag& Cue)
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (ATacPlayerController* Controller = Cast<ATacPlayerController>(It->Get()))
		{
			Controller->ClientAnnounce(Cue);
		}
	}
}

void ATacGameMode::AnnounceToSide(ETacSide Side, const FGameplayTag& Cue)
{
	const ETacTeam Team = GetTacGameState()->GetTeamOnSide(Side);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		ATacPlayerController* Controller = Cast<ATacPlayerController>(It->Get());
		const ATacPlayerState* Player = Controller ? Controller->GetPlayerState<ATacPlayerState>() : nullptr;
		if (Player && Player->GetTeam() == Team)
		{
			Controller->ClientAnnounce(Cue);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Practice
// ---------------------------------------------------------------------------------------------------------------------

void ATacPracticeMode::InitGameState()
{
	Super::InitGameState();
	GetTacGameState()->SetPractice(true);
	// Bots only join practice when explicitly asked for.
	if (!UGameplayStatics::HasOption(OptionsString, TEXT("Bots")))
	{
		GetBots()->SetFillTarget(0);
	}
}

void ATacPracticeMode::StartPlay()
{
	Super::StartPlay();
	EnterPhase(ETacMatchPhase::Warmup, 0.f);
	GetBots()->BalanceTeams();
	for (APlayerState* PlayerState : TArray<TObjectPtr<APlayerState>>(GetTacGameState()->PlayerArray))
	{
		if (AController* Controller = PlayerState->GetOwningController(); Controller && !Controller->GetPawn())
		{
			SpawnPlayer(*Controller, nullptr);
		}
	}
}
