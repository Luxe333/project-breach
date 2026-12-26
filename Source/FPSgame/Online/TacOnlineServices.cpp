#include "Online/TacOnlineServices.h"

#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "JsonObjectConverter.h"
#include "Match/TacGameState.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#define LOCTEXT_NAMESPACE "TacOnline"

// ---------------------------------------------------------------------------------------------------------------------
// Rating
// ---------------------------------------------------------------------------------------------------------------------

float TacRating::GetExpectedScore(float Own, float Other)
{
	return 1.f / (1.f + FMath::Pow(10.f, (Other - Own) / 400.f));
}

float TacRating::Update(float Own, float Other, float Score)
{
	constexpr float StepSize = 32.f;
	return FMath::Max(0.f, Own + StepSize * (FMath::Clamp(Score, 0.f, 1.f) - GetExpectedScore(Own, Other)));
}

TacRating::FRank TacRating::GetRank(float Rating)
{
	struct FStep
	{
		float Floor;
		FText Name;
	};
	static const FStep Ladder[] = {
		{ 0.f, LOCTEXT("Deckhand", "Deckhand") }, { 900.f, LOCTEXT("Rigger", "Rigger") }, { 1050.f, LOCTEXT("Boatswain", "Boatswain") },
		{ 1200.f, LOCTEXT("Helmsman", "Helmsman") }, { 1350.f, LOCTEXT("Pilot", "Pilot") }, { 1500.f, LOCTEXT("Harbourmaster", "Harbourmaster") } };
	int32 Index = 0;
	while (Index + 1 < UE_ARRAY_COUNT(Ladder) && Rating >= Ladder[Index + 1].Floor)
	{
		++Index;
	}
	FRank Rank;
	Rank.Name = Ladder[Index].Name;
	Rank.Floor = Ladder[Index].Floor;
	Rank.Ceiling = Index + 1 < UE_ARRAY_COUNT(Ladder) ? Ladder[Index + 1].Floor : Rank.Floor;
	return Rank;
}

// ---------------------------------------------------------------------------------------------------------------------
// Local implementations
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
	/** There is no backend, and this class says so instead of pretending to search. */
	class FTacOfflineMatchmaking final : public ITacMatchmakingService
	{
	public:
		virtual bool IsAvailable(FText& OutReason) const override
		{
			OutReason = LOCTEXT("NoBackend", "No matchmaking service is connected to this build. Play against bots, host a private lobby or join a server by address.");
			return false;
		}

		virtual bool StartSearch(ETacQueue Queue, float Rating) override { return false; }
		virtual void CancelSearch() override {}
		virtual ETacSearchState GetState() const override { return ETacSearchState::Idle; }
		virtual FString GetTravelUrl() const override { return FString(); }
	};

	/** Career in a JSON file below Saved. Editable by its owner, hence worthless as proof of anything. */
	class FTacLocalProfile final : public ITacProfileService
	{
	public:
		static constexpr int32 MaxHistory = 50;

		FTacLocalProfile()
		{
			FString Text;
			if (FFileHelper::LoadFileToString(Text, *GetPath()) && !FJsonObjectConverter::JsonObjectStringToUStruct(Text, &Profile))
			{
				UE_LOG(LogTac, Warning, TEXT("Ignoring unreadable profile %s"), *GetPath());
				Profile = FTacProfile();
			}
			Profile.Rating = FMath::IsFinite(Profile.Rating) ? FMath::Clamp(Profile.Rating, 0.f, 4000.f) : FTacProfile::StartingRating;
		}

		virtual const FTacProfile& GetProfile() const override { return Profile; }
		virtual FText GetSourceName() const override { return LOCTEXT("LocalSource", "Stored on this computer"); }

		virtual void RecordMatch(const FTacMatchRecord& Record, float OpponentRating) override
		{
			Profile.Rating = TacRating::Update(Profile.Rating, OpponentRating, Record.IsDraw() ? 0.5f : (Record.IsWin() ? 1.f : 0.f));
			++Profile.Matches;
			Profile.Wins += Record.IsWin() ? 1 : 0;
			Profile.Draws += Record.IsDraw() ? 1 : 0;

			FTacCombatStats& Totals = Profile.Totals;
			Totals.Kills += Record.Stats.Kills;
			Totals.Deaths += Record.Stats.Deaths;
			Totals.Assists += Record.Stats.Assists;
			Totals.HeadshotKills += Record.Stats.HeadshotKills;
			Totals.Damage += Record.Stats.Damage;
			Totals.Objectives += Record.Stats.Objectives;
			Totals.Standouts += Record.Stats.Standouts;

			Profile.History.Insert(Record, 0);
			Profile.History[0].RatingAfter = Profile.Rating;
			Profile.History.SetNum(FMath::Min(Profile.History.Num(), MaxHistory));

			FString Text;
			if (!FJsonObjectConverter::UStructToJsonObjectString(Profile, Text) || !FFileHelper::SaveStringToFile(Text, *GetPath()))
			{
				UE_LOG(LogTac, Warning, TEXT("Could not write profile %s"), *GetPath());
			}
		}

	private:
		static FString GetPath() { return FPaths::ProjectSavedDir() / TEXT("Profile") / TEXT("Career.json"); }

		FTacProfile Profile;
	};
}

// ---------------------------------------------------------------------------------------------------------------------
// Subsystem
// ---------------------------------------------------------------------------------------------------------------------

void UTacOnlineSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Matchmaking = MakeUnique<FTacOfflineMatchmaking>();
	Profiles = MakeUnique<FTacLocalProfile>();
	if (GEngine)
	{
		GEngine->OnNetworkFailure().AddUObject(this, &UTacOnlineSubsystem::HandleNetworkFailure);
		GEngine->OnTravelFailure().AddUObject(this, &UTacOnlineSubsystem::HandleTravelFailure);
	}
}

void UTacOnlineSubsystem::Deinitialize()
{
	if (GEngine)
	{
		GEngine->OnNetworkFailure().RemoveAll(this);
		GEngine->OnTravelFailure().RemoveAll(this);
	}
	Matchmaking.Reset();
	Profiles.Reset();
	Super::Deinitialize();
}

void UTacOnlineSubsystem::HandleNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Error)
{
	// One PIE process can host several games. Only listen to our own.
	if (World && World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	switch (Failure)
	{
	case ENetworkFailure::PendingConnectionFailure:
	case ENetworkFailure::FailureReceived:
		// Refused by the server, with a reason a player can act on (see ATacGameMode::PreLogin).
		ConnectionError = Error.IsEmpty() ? LOCTEXT("Refused", "The server did not accept the connection.") : FText::FromString(Error);
		break;
	case ENetworkFailure::ConnectionTimeout:
		ConnectionError = LOCTEXT("Timeout", "The server does not answer.");
		break;
	case ENetworkFailure::OutdatedClient:
	case ENetworkFailure::OutdatedServer:
	case ENetworkFailure::NetGuidMismatch:
	case ENetworkFailure::NetChecksumMismatch:
		ConnectionError = LOCTEXT("Version", "The server runs a different version of the game.");
		break;
	default:
		ConnectionError = LOCTEXT("Lost", "The connection to the server was lost.");
		break;
	}
	UE_LOG(LogTacNet, Warning, TEXT("Network failure %s: %s"), ENetworkFailure::ToString(Failure), *Error);
}

void UTacOnlineSubsystem::HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error)
{
	if (ConnectionError.IsEmpty() && (!World || World->GetGameInstance() == GetGameInstance()))
	{
		ConnectionError = LOCTEXT("Travel", "The match could not be opened.");
	}
	UE_LOG(LogTacNet, Warning, TEXT("Travel failure %s: %s"), ETravelFailure::ToString(Failure), *Error);
}

FText UTacOnlineSubsystem::TakeConnectionError()
{
	const FText Result = ConnectionError;
	ConnectionError = FText::GetEmpty();
	return Result;
}

void UTacOnlineSubsystem::RecordFinishedMatch(const ATacPlayerState& LocalPlayer, const ATacGameState& Match)
{
	if (!Tac::IsPlayingTeam(LocalPlayer.GetTeam()) || Match.IsPractice())
	{
		return;
	}
	FTacMatchRecord Record;
	Record.FinishedUtc = FDateTime::UtcNow();
	Record.Map = UWorld::RemovePIEPrefix(Match.GetWorld()->GetMapName());
	Record.Rules = Match.GetRules().DisplayName.ToString();
	Record.OwnScore = Match.GetScore(LocalPlayer.GetTeam());
	Record.OtherScore = Match.GetScore(Tac::OtherTeam(LocalPlayer.GetTeam()));
	Record.Stats = LocalPlayer.GetStats();
	Record.Humans = 0;
	for (const APlayerState* Player : Match.PlayerArray)
	{
		Record.Humans += Player && !Player->IsABot() ? 1 : 0;
	}
	// Bots have no rating of their own; they count as an average opponent.
	Profiles->RecordMatch(Record, FTacProfile::StartingRating);
}

#undef LOCTEXT_NAMESPACE
