#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TacReplayController.generated.h"

class ATacCharacter;
class UDemoNetDriver;

/** One recorded match on this computer. */
struct FTacReplayFile
{
	/** Name to play it with. */
	FString Name;
	FDateTime Recorded;
	int64 Size = 0;
};

/**
 * Camera operator of a replay: looks through the eyes of any player or flies freely.
 *
 * Left and right mouse button change the player, space switches to the free camera and back, P pauses, the arrow keys
 * jump ten seconds, escape returns to the menu.
 */
UCLASS()
class FPSGAME_API ATacReplayController : public APlayerController
{
	GENERATED_BODY()

public:
	ATacReplayController();

	virtual void PlayerTick(float DeltaTime) override;

	/** Null while flying freely. */
	const ATacCharacter* GetFollowed() const;
	bool IsReplayPaused() const { return bPaused; }
	float GetReplayTime() const;
	float GetReplayLength() const;

	/** Newest first. */
	static TArray<FTacReplayFile> FindReplays();

protected:
	virtual void BeginPlay() override;

private:
	void Follow(int32 Direction);
	void SetFreeCamera(bool bFree);
	void Skip(float Seconds);
	UDemoNetDriver* GetDemoDriver() const;

	/** Characters are replaced every round, players are not. */
	TWeakObjectPtr<APlayerState> Player;
	bool bFreeCamera = false;
	bool bPaused = false;
};
