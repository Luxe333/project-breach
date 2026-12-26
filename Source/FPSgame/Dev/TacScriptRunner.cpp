#include "Dev/TacScriptRunner.h"

#include "AudioMixerBlueprintLibrary.h"
#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Camera/CameraActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/TacContent.h"
#include "Cosmetics/TacLocker.h"
#include "Data/TacItemDefinition.h"
#include "Player/TacPlayerController.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FPSgame.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "InputKeyEventArgs.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Weapons/TacFirearm.h"
#include "Weapons/TacWeapon.h"
#include "RHI.h"
#include "RenderTimer.h"
#include "Widgets/SWindow.h"

bool UTacScriptRunner::ShouldCreateSubsystem(UObject* Outer) const
{
#if UE_BUILD_SHIPPING
	return false;
#else
	FString File;
	return FParse::Value(FCommandLine::Get(), TEXT("TacScript="), File) && Super::ShouldCreateSubsystem(Outer);
#endif
}

void UTacScriptRunner::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString File;
	FParse::Value(FCommandLine::Get(), TEXT("TacScript="), File);
	TArray<FString> Lines;
	if (!FFileHelper::LoadFileToStringArray(Lines, *File))
	{
		UE_LOG(LogTac, Error, TEXT("Script '%s' could not be read"), *File);
		return;
	}
	for (const FString& Line : Lines)
	{
		FString Time;
		FString Command;
		const FString Clean = Line.TrimStartAndEnd();
		if (!Clean.IsEmpty() && !Clean.StartsWith(TEXT("#")) && Clean.Split(TEXT(" "), &Time, &Command))
		{
			Steps.Add({ FCString::Atod(*Time), Command.TrimStart() });
		}
	}
	Steps.StableSort([](const FStep& A, const FStep& B) { return A.Time < B.Time; });
	UE_LOG(LogTac, Log, TEXT("Script '%s': %d steps"), *File, Steps.Num());
}

void UTacScriptRunner::Tick(float DeltaTime)
{
	const double Now = FPlatformTime::Seconds();
	if (StartTime < 0.0)
	{
		StartTime = Now;
	}
	UpdateMeasurement(static_cast<float>(FApp::GetDeltaTime()));
	for (int32 Index = Held.Num() - 1; Index >= 0; --Index)
	{
		if (Now >= Held[Index].ReleaseTime)
		{
			const FKey Key = Held[Index].Key;
			Held.RemoveAt(Index);
			SendKey(Key, false);
		}
	}
	while (Next < Steps.Num() && Now - StartTime >= Steps[Next].Time)
	{
		// Advance first: a command may travel to another map or end the game.
		const FString Command = Steps[Next++].Command;
		UE_LOG(LogTac, Display, TEXT("[script] %s"), *Command);
		Execute(Command);
	}
}

void UTacScriptRunner::UpdateMeasurement(float DeltaTime)
{
	if (!Measurement)
	{
		return;
	}
	if (FPlatformTime::Seconds() < Measurement->EndTime)
	{
		Measurement->FrameTimes.Add(DeltaTime * 1000.f);
		Measurement->GameThread += FPlatformTime::ToMilliseconds(GGameThreadTime);
		Measurement->RenderThread += FPlatformTime::ToMilliseconds(GRenderThreadTime);
		Measurement->Gpu += FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
		return;
	}
	TArray<float>& Times = Measurement->FrameTimes;
	if (Times.Num() > 0)
	{
		Times.Sort();
		double Total = 0.0;
		for (const float Time : Times)
		{
			Total += Time;
		}
		const double Count = Times.Num();
		const float Slow = Times[FMath::Min(Times.Num() - 1, FMath::FloorToInt32(Count * 0.99))];
		UE_LOG(LogTac, Display, TEXT("[measure] %-24s %6.1f fps, 1%% low %6.1f fps, worst %5.1f ms | game %5.2f  render %5.2f  gpu %5.2f ms"), *Measurement->Name,
			1000.0 * Count / Total, 1000.f / Slow, Times.Last(), Measurement->GameThread / Count, Measurement->RenderThread / Count, Measurement->Gpu / Count);
	}
	Measurement.Reset();
}

void UTacScriptRunner::Execute(const FString& Command)
{
	TArray<FString> Words;
	Command.ParseIntoArrayWS(Words);
	const auto Number = [&Words](int32 Index, float Default) { return Words.IsValidIndex(Index) ? FCString::Atof(*Words[Index]) : Default; };
	if (Words.Num() >= 2 && Words[0] == TEXT("press"))
	{
		const FKey Key(*Words[1]);
		if (!Key.IsValid())
		{
			UE_LOG(LogTac, Error, TEXT("[script] unknown key %s"), *Words[1]);
			return;
		}
		SendKey(Key, true);
		Held.Add({ Key, FPlatformTime::Seconds() + FMath::Max(0.03f, Number(2, 0.05f)) });
	}
	else if (Words.Num() >= 1 && Words[0] == TEXT("snipe"))
	{
		Snipe(Words.IsValidIndex(1) && Words[1] == TEXT("moving"));
	}
	else if (Words.Num() >= 3 && Words[0] == TEXT("look"))
	{
		Look(Number(1, 0.f), Number(2, 0.f));
	}
	else if (Words.Num() >= 3 && (Words[0] == TEXT("click") || Words[0] == TEXT("hover")))
	{
		Point(Number(1, 0.f), Number(2, 0.f), Words[0] == TEXT("click"));
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("type"))
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		for (const TCHAR Letter : Command.RightChop(5))
		{
			Slate.ProcessKeyCharEvent(FCharacterEvent(Letter, FModifierKeysState(), Slate.GetUserIndexForKeyboard(), false));
		}
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("record"))
	{
		if (Words[1] == TEXT("stop"))
		{
			UAudioMixerBlueprintLibrary::StopRecordingOutput(GetWorld(), EAudioRecordingExportType::WavFile, Recording, FString());
		}
		else
		{
			Recording = Words[1];
			UAudioMixerBlueprintLibrary::StartRecordingOutput(GetWorld(), 60.f);
		}
	}
	else if (Words.Num() >= 4 && Words[0] == TEXT("place"))
	{
		APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
		ACharacter* Body = Controller ? Controller->GetCharacter() : nullptr;
		if (Body && Body->HasAuthority())
		{
			const FRotator Facing(0.f, Number(3, 0.f), 0.f);
			Body->TeleportTo(FVector(Number(1, 0.f) * 100.f, Number(2, 0.f) * 100.f, Body->GetActorLocation().Z), Facing);
			Body->GetCharacterMovement()->StopMovementImmediately();
			Controller->SetControlRotation(Facing);
		}
	}
	else if (Words.Num() >= 1 && Words[0] == TEXT("speed"))
	{
		const APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
		if (const ACharacter* Body = Controller ? Controller->GetCharacter() : nullptr)
		{
			UE_LOG(LogTac, Display, TEXT("[speed] %s %.0f cm/s %s frame %llu %.1f ms"), Words.IsValidIndex(1) ? *Words[1] : TEXT(""), Body->GetVelocity().Size2D(),
				Body->GetCharacterMovement()->IsFalling() ? TEXT("air") : TEXT("ground"), GFrameCounter, FApp::GetDeltaTime() * 1000.0);
		}
	}
	else if (Words.Num() >= 6 && Words[0] == TEXT("camera"))
	{
		// Looks at the scene from a fixed point (metres, degrees): the own body and third-person weapon become visible.
		APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
		const FVector Location(Number(1, 0.f) * 100.f, Number(2, 0.f) * 100.f, Number(3, 0.f) * 100.f);
		ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(Location, FRotator(Number(5, 0.f), Number(4, 0.f), 0.f));
		if (ATacPlayerController* Player = Cast<ATacPlayerController>(Controller); Player && Camera)
		{
			Player->SetViewOverride(Camera);
		}
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("pawn"))
	{
		// Drives the player's own character directly, whatever the camera is looking at.
		const APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
		if (ATacCharacter* Body = Controller ? Cast<ATacCharacter>(Controller->GetPawn()) : nullptr)
		{
			if (Words[1] == TEXT("alt"))
			{
				Body->PressAltFire();
				Body->ReleaseAltFire();
			}
			else
			{
				Body->PressFire();
				Body->ReleaseFire();
			}
		}
	}
	else if (Words.Num() >= 1 && Words[0] == TEXT("skins"))
	{
		// Every weapon this machine knows about, with the finish it shows.
		int32 Dressed = 0;
		int32 Total = 0;
		for (TActorIterator<ATacWeapon> It(GetWorld()); It; ++It)
		{
			const UTacSkinDefinition* Finish = It->GetSkin();
			const APawn* Holder = Cast<APawn>(It->GetOwner());
			const APlayerState* Player = Holder ? Holder->GetPlayerState() : nullptr;
			++Total;
			Dressed += Finish ? 1 : 0;
			if (Finish)
			{
				UE_LOG(LogTac, Display, TEXT("[skins] %s carries %s in %s"), Player ? *Player->GetPlayerName() : TEXT("nobody"), *GetNameSafe(It->GetDefinition()), *Finish->GetName());
			}
		}
		UE_LOG(LogTac, Display, TEXT("[skins] %d of %d weapons wear a finish (%s)"), Dressed, Total, GetWorld()->GetNetMode() == NM_Client ? TEXT("client") : TEXT("server"));
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("coins"))
	{
		if (UTacLockerSubsystem* Locker = GetGameInstance()->GetSubsystem<UTacLockerSubsystem>())
		{
			Locker->GrantCoins(FMath::RoundToInt(Number(1, 0.f)));
			UE_LOG(LogTac, Display, TEXT("[locker] %d coins"), Locker->GetLocker().GetCoins());
		}
	}
	else if (Words.Num() >= 2 && (Words[0] == TEXT("equipskin") || Words[0] == TEXT("grantskin")))
	{
		// Grants the finish if needed, equips it and tells the server, so a running match shows it at once.
		UTacLockerSubsystem* Locker = GetGameInstance()->GetSubsystem<UTacLockerSubsystem>();
		const UTacSkinDefinition* Skin = UTacContent::Get().GetCosmetics().FindSkin(FName(*(TEXT("DA_Skin_") + Words[1])));
		if (Locker && Skin)
		{
			if (Locker->GetLocker().CountOwned(Skin->GetFName()) == 0 || Words[0] == TEXT("grantskin"))
			{
				Locker->GrantSkin(*Skin);
			}
			if (Words[0] == TEXT("equipskin"))
			{
				Locker->Equip(*Skin);
			}
			if (ATacPlayerController* Controller = Cast<ATacPlayerController>(GetGameInstance()->GetFirstLocalPlayerController()))
			{
				Controller->ServerSetCosmetics(Locker->GetLocker().BuildChoices(UTacContent::Get().GetCosmetics(), UTacContent::Get().GetCatalog()));
			}
		}
		UE_LOG(LogTac, Display, TEXT("[locker] %s %s"), *Words[0], Skin ? *Skin->GetName() : TEXT("unknown finish"));
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("unbox"))
	{
		UTacLockerSubsystem* Locker = GetGameInstance()->GetSubsystem<UTacLockerSubsystem>();
		const UTacCaseDefinition* Case = UTacContent::Get().GetCosmetics().FindCase(FName(*(TEXT("DA_Case_") + Words[1])));
		FTacOwnedSkin Item;
		const ETacUnboxResult Result = Locker && Case ? Locker->OpenCase(*Case, Item) : ETacUnboxResult::EmptyCase;
		UE_LOG(LogTac, Display, TEXT("[locker] unbox %s: %d %s, %d coins left"), *Words[1], static_cast<int32>(Result), *Item.Skin.ToString(), Locker ? Locker->GetLocker().GetCoins() : 0);
	}
	else if (Words.Num() >= 2 && Words[0] == TEXT("measure"))
	{
		Measurement.Emplace();
		Measurement->Name = Words.IsValidIndex(2) ? Words[2] : TEXT("unnamed");
		Measurement->EndTime = FPlatformTime::Seconds() + Number(1, 5.f);
	}
	else if (APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController())
	{
		Controller->ConsoleCommand(Command, true);
	}
	else if (GEngine)
	{
		GEngine->Exec(GetWorld(), *Command);
	}
}

void UTacScriptRunner::SendKey(const FKey& Key, bool bDown)
{
	if (!Key.IsMouseButton() && FSlateApplication::IsInitialized())
	{
		// Through Slate, so that an open menu gets the key before the game does.
		const FKeyEvent Event(Key, FModifierKeysState(), FSlateApplication::Get().GetUserIndexForKeyboard(), false, 0, 0);
		if (bDown)
		{
			FSlateApplication::Get().ProcessKeyDownEvent(Event);
		}
		else
		{
			FSlateApplication::Get().ProcessKeyUpEvent(Event);
		}
		return;
	}
	if (APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController())
	{
		Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, Key, bDown ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
	}
}

void UTacScriptRunner::Look(float Right, float Down)
{
	if (APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController())
	{
		const float Delta = GetWorld()->GetDeltaSeconds();
		Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::MouseX, Right, Delta, 1, FPlatformTime::Cycles64()));
		Controller->InputKey(FInputKeyEventArgs(nullptr, INPUTDEVICEID_NONE, EKeys::MouseY, -Down, Delta, 1, FPlatformTime::Cycles64()));
	}
}

void UTacScriptRunner::Snipe(bool bMovingOnly)
{
#if !UE_BUILD_SHIPPING
	APlayerController* Controller = GetGameInstance()->GetFirstLocalPlayerController();
	const ATacCharacter* Self = Controller ? Cast<ATacCharacter>(Controller->GetPawn()) : nullptr;
	const ATacFirearm* Firearm = Self ? Cast<ATacFirearm>(Self->GetInventory()->GetActiveWeapon()) : nullptr;
	if (!Firearm || !Firearm->CanFire())
	{
		return;
	}
	const ATacCharacter* Best = nullptr;
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		const bool bWanted = *It != Self && It->IsAlive() && !Self->IsFriendly(*It) && (!bMovingOnly || It->GetVelocity().Size2D() > 50.0);
		if (bWanted && (!Best || Self->GetDistanceTo(*It) < Self->GetDistanceTo(Best)))
		{
			Best = *It;
		}
	}
	if (Best)
	{
		const FVector Belly = Best->GetMesh()->GetBoneLocation(TEXT("spine_02"));
		Controller->SetControlRotation((Belly - Self->GetShotOrigin()).Rotation());
		UE_LOG(LogTac, Display, TEXT("[snipe] %.0f m, target speed %.0f cm/s"), Self->GetDistanceTo(Best) / 100.f, Best->GetVelocity().Size2D());
		Execute(TEXT("press LeftMouseButton 0.04"));
	}
#endif
}

void UTacScriptRunner::Point(float X, float Y, bool bClick)
{
	const UGameViewportClient* Viewport = GetGameInstance()->GetGameViewportClient();
	const TSharedPtr<SWindow> Window = Viewport ? Viewport->GetWindow() : nullptr;
	if (!Window)
	{
		return;
	}
	FSlateApplication& Slate = FSlateApplication::Get();
	const FSlateRect Area = Window->GetClientRectInScreen();
	const FVector2D Position(FMath::Lerp(Area.Left, Area.Right, X), FMath::Lerp(Area.Top, Area.Bottom, Y));
	const FVector2D Previous = Slate.GetCursorPos();
	Slate.SetCursorPos(Position);
	const TSet<FKey> Pressed;
	Slate.ProcessMouseMoveEvent(FPointerEvent(Slate.GetUserIndexForMouse(), FSlateApplication::CursorPointerIndex, Position, Previous, Pressed, EKeys::Invalid, 0.f, FModifierKeysState()));
	if (bClick)
	{
		const TSet<FKey> Down = { EKeys::LeftMouseButton };
		Slate.ProcessMouseButtonDownEvent(Window->GetNativeWindow(), FPointerEvent(Slate.GetUserIndexForMouse(), FSlateApplication::CursorPointerIndex, Position, Position, Down, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
		Slate.ProcessMouseButtonUpEvent(FPointerEvent(Slate.GetUserIndexForMouse(), FSlateApplication::CursorPointerIndex, Position, Position, Pressed, EKeys::LeftMouseButton, 0.f, FModifierKeysState()));
	}
}
