#pragma once

#include "CoreMinimal.h"
#include "Match/TacPlayerState.h"
#include "Engine/EngineBaseTypes.h"
#include "Net/Core/Connection/NetEnums.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TacOnlineServices.generated.h"

class ATacGameState;
class UNetDriver;

/** Pool a player wants to be matched in. */
UENUM(BlueprintType)
enum class ETacQueue : uint8
{
	Ranked,
	Casual
};

UENUM(BlueprintType)
enum class ETacSearchState : uint8
{
	Idle,
	Searching,
	MatchFound,
	Failed
};

/** One finished match from the point of view of the local player. */
USTRUCT(BlueprintType)
struct FTacMatchRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FDateTime FinishedUtc;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FString Map;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FString Rules;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 OwnScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 OtherScore = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	FTacCombatStats Stats;

	/** Human players in the match, including the local one. */
	UPROPERTY(BlueprintReadOnly, Category = "Record")
	int32 Humans = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Record")
	float RatingAfter = 0.f;

	bool IsWin() const { return OwnScore > OtherScore; }
	bool IsDraw() const { return OwnScore == OtherScore; }
};

/** Career of one player. */
USTRUCT(BlueprintType)
struct FTacProfile
{
	GENERATED_BODY()

	static constexpr float StartingRating = 1000.f;

	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	float Rating = StartingRating;

	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	int32 Matches = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	int32 Wins = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	int32 Draws = 0;

	/** Sum over all matches. */
	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	FTacCombatStats Totals;

	/** Newest first. */
	UPROPERTY(BlueprintReadOnly, Category = "Profile")
	TArray<FTacMatchRecord> History;
};

/** Rating arithmetic (Elo) and the rank ladder. Pure functions, shared by the local profile and a future backend. */
namespace TacRating
{
	/** Probability that a player of rating Own beats one of rating Other. */
	FPSGAME_API float GetExpectedScore(float Own, float Other);

	/** Score: 1 win, 0.5 draw, 0 loss. */
	FPSGAME_API float Update(float Own, float Other, float Score);

	struct FRank
	{
		FText Name;
		float Floor = 0.f;
		/** Rating at which the next rank begins. Equal to Floor for the highest one. */
		float Ceiling = 0.f;
	};
	FPSGAME_API FRank GetRank(float Rating);
}

/**
 * Finds opponents and a server to play on. The game only ever talks to this interface.
 * A production implementation would wrap a matchmaking backend and hand out server addresses with one-time tickets.
 */
class FPSGAME_API ITacMatchmakingService
{
public:
	virtual ~ITacMatchmakingService() = default;

	/** False while nobody can be matched, with a reason that can be shown to the player. */
	virtual bool IsAvailable(FText& OutReason) const = 0;
	virtual bool StartSearch(ETacQueue Queue, float Rating) = 0;
	virtual void CancelSearch() = 0;
	virtual ETacSearchState GetState() const = 0;

	/** URL of the server once a match was found, including the ticket. */
	virtual FString GetTravelUrl() const = 0;
};

/** Stores careers. A production implementation would read what the dedicated servers report, never what clients claim. */
class FPSGAME_API ITacProfileService
{
public:
	virtual ~ITacProfileService() = default;

	virtual const FTacProfile& GetProfile() const = 0;
	virtual void RecordMatch(const FTacMatchRecord& Record, float OpponentRating) = 0;
	/** Where the numbers come from, so the interface never presents local data as an official ranking. */
	virtual FText GetSourceName() const = 0;
};

/** Entry point to all online services. Swap the implementations in Initialize once a backend exists. */
UCLASS()
class FPSGAME_API UTacOnlineSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	ITacMatchmakingService& GetMatchmaking() const { return *Matchmaking; }
	ITacProfileService& GetProfiles() const { return *Profiles; }

	/** Why the last connection ended or never came about. Empty if there is nothing to report. Reading it clears it. */
	FText TakeConnectionError();

	/** Called once on the machine of every human player when a match has ended. */
	void RecordFinishedMatch(const ATacPlayerState& LocalPlayer, const ATacGameState& Match);

private:
	void HandleNetworkFailure(UWorld* World, UNetDriver* Driver, ENetworkFailure::Type Failure, const FString& Error);
	void HandleTravelFailure(UWorld* World, ETravelFailure::Type Failure, const FString& Error);

	FText ConnectionError;
	TUniquePtr<ITacMatchmakingService> Matchmaking;
	TUniquePtr<ITacProfileService> Profiles;
};
