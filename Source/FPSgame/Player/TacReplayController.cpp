#include "Player/TacReplayController.h"

#include "Character/TacCharacter.h"
#include "Engine/DemoNetDriver.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/SpectatorPawn.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "Match/TacTravel.h"
#include "Misc/Paths.h"
#include "Settings/TacProjectSettings.h"
#include "Settings/TacUserSettings.h"

namespace
{
	constexpr float SkipSeconds = 10.f;
}

ATacReplayController::ATacReplayController()
{
	bShowMouseCursor = false;
	bAutoManageActiveCameraTarget = false;
	bShouldPerformFullTickWhenPaused = true;
}

void ATacReplayController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
	UTacUserSettings::Get().ApplyRuntimeSettings(GetWorld());
	if (UClass* HUDClass = UTacProjectSettings::Get().ReplayHUDClass.TryLoadClass<AHUD>())
	{
		ClientSetHUD(HUDClass);
	}
}

UDemoNetDriver* ATacReplayController::GetDemoDriver() const
{
	return GetWorld()->GetDemoNetDriver();
}

float ATacReplayController::GetReplayTime() const
{
	return GetDemoDriver() ? GetDemoDriver()->GetDemoCurrentTime() : 0.f;
}

float ATacReplayController::GetReplayLength() const
{
	return GetDemoDriver() ? GetDemoDriver()->GetDemoTotalTime() : 0.f;
}

const ATacCharacter* ATacReplayController::GetFollowed() const
{
	return bFreeCamera ? nullptr : Cast<ATacCharacter>(GetViewTarget());
}

void ATacReplayController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	if (WasInputKeyJustPressed(EKeys::Escape))
	{
		TacTravel::ToMenu(this);
		return;
	}
	if (WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		SetFreeCamera(!bFreeCamera);
	}
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		Follow(1);
	}
	else if (WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		Follow(-1);
	}
	if (WasInputKeyJustPressed(EKeys::P))
	{
		bPaused = !bPaused;
		GetWorldSettings()->SetPauserPlayerState(bPaused ? PlayerState : nullptr);
	}
	if (WasInputKeyJustPressed(EKeys::Right))
	{
		Skip(SkipSeconds);
	}
	else if (WasInputKeyJustPressed(EKeys::Left))
	{
		Skip(-SkipSeconds);
	}

	if (!bFreeCamera)
	{
		// The body of the chosen player changes with every round, and dead players are not worth watching.
		const ATacCharacter* Body = Player.IsValid() ? Cast<ATacCharacter>(Player->GetPawn()) : nullptr;
		if (!Body || !Body->IsAlive())
		{
			Follow(1);
		}
		else if (GetViewTarget() != Body)
		{
			SetViewTarget(const_cast<ATacCharacter*>(Body));
		}
	}
}

void ATacReplayController::Follow(int32 Direction)
{
	TArray<ATacCharacter*> Bodies;
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && It->GetPlayerState())
		{
			Bodies.Add(*It);
		}
	}
	if (Bodies.Num() == 0)
	{
		return;
	}
	Bodies.Sort([](const ATacCharacter& A, const ATacCharacter& B) { return A.GetPlayerState()->GetPlayerId() < B.GetPlayerState()->GetPlayerId(); });
	const int32 Current = Bodies.IndexOfByPredicate([this](const ATacCharacter* Body) { return Body->GetPlayerState() == Player.Get(); });
	ATacCharacter* Chosen = Bodies[Current == INDEX_NONE ? 0 : (Current + Direction + Bodies.Num()) % Bodies.Num()];
	Player = Chosen->GetPlayerState();
	bFreeCamera = false;
	SetViewTarget(Chosen);
}

void ATacReplayController::SetFreeCamera(bool bFree)
{
	bFreeCamera = bFree;
	if (bFree && GetSpectatorPawn())
	{
		// Continue from where the player was looking.
		FVector Location;
		FRotator Rotation;
		GetPlayerViewPoint(Location, Rotation);
		GetSpectatorPawn()->SetActorLocation(Location);
		SetControlRotation(FRotator(Rotation.Pitch, Rotation.Yaw, 0.0));
		SetViewTarget(GetSpectatorPawn());
	}
}

void ATacReplayController::Skip(float Seconds)
{
	if (UDemoNetDriver* Driver = GetDemoDriver())
	{
		Driver->GotoTimeInSeconds(FMath::Clamp(GetReplayTime() + Seconds, 0.f, FMath::Max(0.f, GetReplayLength() - 1.f)));
	}
}

TArray<FTacReplayFile> ATacReplayController::FindReplays()
{
	TArray<FTacReplayFile> Result;
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Demos");
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.replay")), true, false);
	for (const FString& File : Files)
	{
		const FFileStatData Data = IFileManager::Get().GetStatData(*(Folder / File));
		Result.Add({ FPaths::GetBaseFilename(File), Data.ModificationTime, Data.FileSize });
	}
	Result.Sort([](const FTacReplayFile& A, const FTacReplayFile& B) { return A.Recorded > B.Recorded; });
	return Result;
}
