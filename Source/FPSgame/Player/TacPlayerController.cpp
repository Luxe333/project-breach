#include "Player/TacPlayerController.h"

#include "Character/TacCharacter.h"
#include "Character/TacInteraction.h"
#include "Character/TacInventoryComponent.h"
#include "Character/TacViewmodelComponent.h"
#include "Core/TacContent.h"
#include "Core/TacGameplayTags.h"
#include "Cosmetics/TacLocker.h"
#include "Data/TacInputConfig.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Economy/TacEconomy.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "FPSgame.h"
#include "GameFramework/HUD.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Online/TacOnlineServices.h"
#include "Player/TacTeamView.h"
#include "Settings/TacProjectSettings.h"
#include "Settings/TacUserSettings.h"
#include "TimerManager.h"
#include "Weapons/TacFirearm.h"

namespace
{
	/** Seconds the player keeps looking at their own body. */
	constexpr double DeathCameraTime = 2.2;

}

ATacPlayerController::ATacPlayerController()
{
	bShowMouseCursor = false;
	bAutoManageActiveCameraTarget = true;
	TeamView = CreateDefaultSubobject<UTacTeamViewComponent>(TEXT("TeamView"));
}

void ATacPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (IsLocalController())
	{
		SetInputMode(FInputModeGameOnly());
		if (UClass* HUDClass = UTacProjectSettings::Get().MatchHUDClass.TryLoadClass<AHUD>())
		{
			ClientSetHUD(HUDClass);
		}
		const UTacUserSettings& Settings = UTacUserSettings::Get();
		Settings.ApplyRuntimeSettings(GetWorld());
		if (!Settings.PlayerName.IsEmpty())
		{
			ServerSetPlayerName(Settings.PlayerName);
		}
		if (UTacLockerSubsystem* Locker = UTacLockerSubsystem::Get(this))
		{
			Locker->ResetMatchCoins();
			const TArray<FTacSkinChoice> Choices = Locker->GetLocker().BuildChoices(UTacContent::Get().GetCosmetics(), UTacContent::Get().GetCatalog());
			if (Choices.Num() > 0)
			{
				ServerSetCosmetics(Choices);
			}
		}
	}
}

ATacCharacter* ATacPlayerController::GetTacCharacter() const
{
	return Cast<ATacCharacter>(GetPawn());
}

ATacCharacter* ATacPlayerController::GetViewedCharacter() const
{
	return Cast<ATacCharacter>(GetViewTarget());
}

bool ATacPlayerController::IsSpectatingOther() const
{
	const ATacCharacter* Viewed = GetViewedCharacter();
	return Viewed && Viewed != GetPawn();
}

// ---------------------------------------------------------------------------------------------------------------------
// Input
// ---------------------------------------------------------------------------------------------------------------------

void ATacPlayerController::RebuildInputMappings()
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* Subsystem = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	if (!Subsystem)
	{
		return;
	}
	if (MappingContext)
	{
		Subsystem->RemoveMappingContext(MappingContext);
	}
	MappingContext = UTacContent::Get().GetInput().BuildMappingContext(this, UTacUserSettings::Get().KeyOverrides);
	Subsystem->AddMappingContext(MappingContext, 0);
}

void ATacPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(InputComponent);
	if (!Input)
	{
		UE_LOG(LogTac, Error, TEXT("Enhanced Input is not the default input component class. Check DefaultInput.ini."));
		return;
	}
	const UTacInputConfig& Config = UTacContent::Get().GetInput();
	const auto Find = [&Config](const FGameplayTag& Tag)
	{
		const UInputAction* Action = Config.FindAction(Tag);
		UE_CLOG(!Action, LogTac, Warning, TEXT("No input action for %s"), *Tag.ToString());
		return Action;
	};
	const auto Bind = [this, Input, &Find](const FGameplayTag& Tag, ETriggerEvent Event, auto Function)
	{
		if (const UInputAction* Action = Find(Tag))
		{
			Input->BindAction(Action, Event, this, Function);
		}
	};
	const auto BindHold = [&Bind](const FGameplayTag& Tag, auto Pressed, auto Released)
	{
		Bind(Tag, ETriggerEvent::Started, Pressed);
		Bind(Tag, ETriggerEvent::Completed, Released);
		Bind(Tag, ETriggerEvent::Canceled, Released);
	};

	Bind(TacTags::Input_Move, ETriggerEvent::Triggered, &ATacPlayerController::HandleMove);
	Bind(TacTags::Input_Look, ETriggerEvent::Triggered, &ATacPlayerController::HandleLook);
	BindHold(TacTags::Input_Jump, &ATacPlayerController::HandleJump, &ATacPlayerController::HandleJumpReleased);
	BindHold(TacTags::Input_Crouch, &ATacPlayerController::HandleCrouch, &ATacPlayerController::HandleCrouchReleased);
	BindHold(TacTags::Input_Walk, &ATacPlayerController::HandleWalk, &ATacPlayerController::HandleWalkReleased);
	BindHold(TacTags::Input_Sprint, &ATacPlayerController::HandleSprint, &ATacPlayerController::HandleSprintReleased);
	BindHold(TacTags::Input_Fire, &ATacPlayerController::HandleFire, &ATacPlayerController::HandleFireReleased);
	BindHold(TacTags::Input_AltFire, &ATacPlayerController::HandleAltFire, &ATacPlayerController::HandleAltFireReleased);
	BindHold(TacTags::Input_Interact, &ATacPlayerController::HandleInteract, &ATacPlayerController::HandleInteractReleased);
	BindHold(TacTags::Input_Scoreboard, &ATacPlayerController::HandleScoreboard, &ATacPlayerController::HandleScoreboardReleased);
	Bind(TacTags::Input_Reload, ETriggerEvent::Started, &ATacPlayerController::HandleReload);
	Bind(TacTags::Input_Inspect, ETriggerEvent::Started, &ATacPlayerController::HandleInspect);
	Bind(TacTags::Input_Drop, ETriggerEvent::Started, &ATacPlayerController::HandleDrop);
	Bind(TacTags::Input_LastWeapon, ETriggerEvent::Started, &ATacPlayerController::HandleLastWeapon);
	Bind(TacTags::Input_BuyMenu, ETriggerEvent::Started, &ATacPlayerController::HandleBuyMenu);
	Bind(TacTags::Input_Pause, ETriggerEvent::Started, &ATacPlayerController::HandlePause);

	const auto BindSlot = [this, Input, &Find](const FGameplayTag& Tag, ETacEquipSlot Slot)
	{
		if (const UInputAction* Action = Find(Tag))
		{
			Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Slot](const FInputActionValue&) { HandleSlot(Slot); });
		}
	};
	BindSlot(TacTags::Input_SlotPrimary, ETacEquipSlot::Primary);
	BindSlot(TacTags::Input_SlotSidearm, ETacEquipSlot::Sidearm);
	BindSlot(TacTags::Input_SlotMelee, ETacEquipSlot::Melee);
	BindSlot(TacTags::Input_SlotUtility, ETacEquipSlot::Utility);
	BindSlot(TacTags::Input_SlotDevice, ETacEquipSlot::Device);

	const auto BindCycle = [this, Input, &Find](const FGameplayTag& Tag, int32 Direction)
	{
		if (const UInputAction* Action = Find(Tag))
		{
			Input->BindActionValueLambda(Action, ETriggerEvent::Started, [this, Direction](const FInputActionValue&) { HandleCycle(Direction); });
		}
	};
	BindCycle(TacTags::Input_NextWeapon, 1);
	BindCycle(TacTags::Input_PrevWeapon, -1);
}

void ATacPlayerController::SetMenuOpen(bool bOpen, bool bAllowMovement)
{
	bMenuOpen = bOpen;
	bMenuAllowsMovement = bAllowMovement;
	SetShowMouseCursor(bOpen);
	if (bOpen)
	{
		// The button that opened the menu must not leave the weapon firing behind it.
		if (ATacCharacter* Body = GetTacCharacter())
		{
			Body->ReleaseFire();
			Body->ReleaseAltFire();
		}
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
		FlushPressedKeys();
	}
}

ATacCharacter* ATacPlayerController::GetControllable() const
{
	ATacCharacter* Body = GetTacCharacter();
	return Body && Body->IsAlive() && !bMenuOpen ? Body : nullptr;
}

void ATacPlayerController::HandleMove(const FInputActionValue& Value)
{
	ATacCharacter* Body = GetTacCharacter();
	if (!Body || !Body->IsAlive() || (bMenuOpen && !bMenuAllowsMovement))
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>().GetSafeNormal();	// Diagonals are not faster.
	const FRotationMatrix Frame(FRotator(0.0, GetControlRotation().Yaw, 0.0));
	Body->AddMovementInput(Frame.GetUnitAxis(EAxis::X), Axis.Y);
	Body->AddMovementInput(Frame.GetUnitAxis(EAxis::Y), Axis.X);
}

void ATacPlayerController::HandleLook(const FInputActionValue& Value)
{
	if (bMenuOpen || IsSpectatingOther())
	{
		return;
	}
	const UTacUserSettings& Settings = UTacUserSettings::Get();
	float Scale = Settings.MouseSensitivity * UTacUserSettings::DegreesPerCount;

	// Raw counts times a constant: no smoothing, no acceleration. Zoom divides by the magnification, so a movement on
	// the desk covers the same distance on the screen.
	const ATacCharacter* Body = GetTacCharacter();
	const ATacFirearm* Firearm = Body ? Cast<ATacFirearm>(Body->GetInventory()->GetActiveWeapon()) : nullptr;
	if (Firearm && Firearm->GetZoomFactor() > 1.f)
	{
		Scale *= Settings.ScopedSensitivity / Firearm->GetZoomFactor();
	}
	const FVector2D Counts = Value.Get<FVector2D>();
	AddYawInput(static_cast<float>(Counts.X) * Scale);
	AddPitchInput(static_cast<float>(Counts.Y) * Scale * (Settings.bInvertMouse ? -1.f : 1.f));
}

void ATacPlayerController::HandleJump()
{
	if (ATacCharacter* Body = GetControllable())
	{
		Body->Jump();
	}
}

void ATacPlayerController::HandleJumpReleased()
{
	if (ATacCharacter* Body = GetTacCharacter())
	{
		Body->StopJumping();
	}
}

void ATacPlayerController::HandleCrouch()
{
	if (ATacCharacter* Body = GetControllable())
	{
		bCrouchToggled = !bCrouchToggled;
		Body->SetCrouchHeld(UTacUserSettings::Get().bToggleCrouch ? bCrouchToggled : true);
	}
}

void ATacPlayerController::HandleCrouchReleased()
{
	ATacCharacter* Body = GetTacCharacter();
	if (Body && !UTacUserSettings::Get().bToggleCrouch)
	{
		bCrouchToggled = false;
		Body->SetCrouchHeld(false);
	}
}

void ATacPlayerController::HandleWalk()
{
	if (ATacCharacter* Body = GetControllable())
	{
		bWalkToggled = !bWalkToggled;
		Body->SetWalkHeld(UTacUserSettings::Get().bToggleWalk ? bWalkToggled : true);
	}
}

void ATacPlayerController::HandleWalkReleased()
{
	ATacCharacter* Body = GetTacCharacter();
	if (Body && !UTacUserSettings::Get().bToggleWalk)
	{
		bWalkToggled = false;
		Body->SetWalkHeld(false);
	}
}

void ATacPlayerController::HandleSprint()
{
	if (ATacCharacter* Body = GetControllable())
	{
		Body->SetSprintHeld(true);
	}
}

void ATacPlayerController::HandleSprintReleased()
{
	if (ATacCharacter* Body = GetTacCharacter())
	{
		Body->SetSprintHeld(false);
	}
}

void ATacPlayerController::HandleFire()
{
	if (ATacCharacter* Body = GetControllable())
	{
		Body->PressFire();
	}
	else if (!bMenuOpen)
	{
		SpectateNext(1);
	}
}

void ATacPlayerController::HandleFireReleased()
{
	if (ATacCharacter* Body = GetTacCharacter())
	{
		Body->ReleaseFire();
	}
}

void ATacPlayerController::HandleAltFire()
{
	if (ATacCharacter* Body = GetControllable())
	{
		Body->PressAltFire();
	}
	else if (!bMenuOpen)
	{
		SpectateNext(-1);
	}
}

void ATacPlayerController::HandleAltFireReleased()
{
	if (ATacCharacter* Body = GetTacCharacter())
	{
		Body->ReleaseAltFire();
	}
}

void ATacPlayerController::HandleReload()
{
	const ATacCharacter* Body = GetControllable();
	if (ATacWeapon* Weapon = Body ? Body->GetInventory()->GetActiveWeapon() : nullptr)
	{
		Weapon->RequestReload();
	}
}

void ATacPlayerController::HandleInspect()
{
	if (ATacCharacter* Body = GetControllable())
	{
		Body->Inspect();
	}
}

void ATacPlayerController::HandleInteract()
{
	if (const ATacCharacter* Body = GetControllable())
	{
		Body->GetInteraction()->BeginInteract();
	}
}

void ATacPlayerController::HandleInteractReleased()
{
	if (const ATacCharacter* Body = GetTacCharacter())
	{
		Body->GetInteraction()->EndInteract();
	}
}

void ATacPlayerController::HandleDrop()
{
	if (const ATacCharacter* Body = GetControllable())
	{
		Body->GetInventory()->RequestDrop();
	}
}

void ATacPlayerController::HandleSlot(ETacEquipSlot Slot)
{
	if (const ATacCharacter* Body = GetControllable())
	{
		Body->GetInventory()->EquipSlot(Slot);
	}
}

void ATacPlayerController::HandleCycle(int32 Direction)
{
	if (const ATacCharacter* Body = GetControllable())
	{
		Body->GetInventory()->CycleWeapon(Direction);
	}
}

void ATacPlayerController::HandleLastWeapon()
{
	if (const ATacCharacter* Body = GetControllable())
	{
		Body->GetInventory()->EquipLast();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Spectating
// ---------------------------------------------------------------------------------------------------------------------

void ATacPlayerController::AcknowledgePossession(APawn* InPawn)
{
	Super::AcknowledgePossession(InPawn);
	DeathTime = -1.0;
	bCrouchToggled = false;
	bWalkToggled = false;
	if (InPawn)
	{
		SetViewTarget(InPawn);
	}
}

void ATacPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	if (IsLocalController())
	{
		UpdateSpectating();
	}
}

void ATacPlayerController::UpdateSpectating()
{
	if (ViewOverride.IsValid())
	{
		if (GetViewTarget() != ViewOverride.Get())
		{
			SetViewTarget(ViewOverride.Get());
		}
		return;
	}
	const ATacCharacter* Own = GetTacCharacter();
	if (Own && Own->IsAlive())
	{
		DeathTime = -1.0;
		if (GetViewTarget() != Own)
		{
			SetViewTarget(GetPawn());
		}
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Own && DeathTime < 0.0)
	{
		DeathTime = Now;
	}
	if (Own && Now - DeathTime < DeathCameraTime)
	{
		return;
	}
	const ATacCharacter* Viewed = GetViewedCharacter();
	if (!Viewed || Viewed == Own || !Viewed->IsAlive())
	{
		SpectateNext(1);
	}
}

void ATacPlayerController::SpectateNext(int32 Direction)
{
	const ATacCharacter* Own = GetTacCharacter();
	if (Own && Own->IsAlive())
	{
		return;
	}
	// Players only watch their own team, otherwise the dead could call out the enemy's positions.
	const ATacPlayerState* PlayerInfo = GetPlayerState<ATacPlayerState>();
	const ETacTeam Team = PlayerInfo ? PlayerInfo->GetTeam() : ETacTeam::None;
	TArray<ATacCharacter*> Candidates;
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && It->GetPlayerState() && (Team == ETacTeam::Spectator || It->GetTeam() == Team))
		{
			Candidates.Add(*It);
		}
	}
	if (Candidates.Num() == 0)
	{
		return;
	}
	Candidates.Sort([](const ATacCharacter& A, const ATacCharacter& B) { return A.GetPlayerState()->GetPlayerId() < B.GetPlayerState()->GetPlayerId(); });
	const int32 Current = Candidates.IndexOfByKey(GetViewedCharacter());
	const int32 Next = Current == INDEX_NONE ? 0 : (Current + Direction + Candidates.Num()) % Candidates.Num();
	SetViewTarget(Candidates[Next]);
	Candidates[Next]->GetViewmodel()->OnWeaponChanged();
}

// ---------------------------------------------------------------------------------------------------------------------
// Server requests
// ---------------------------------------------------------------------------------------------------------------------

void ATacPlayerController::RequestPurchase(const UTacItemDefinition* Item)
{
	// Check locally first for instant feedback; the server repeats the same check.
	const ETacPurchaseResult Result = UTacEconomyComponent::CheckPurchase(GetPlayerState<ATacPlayerState>(), Item);
	if (Result != ETacPurchaseResult::Success)
	{
		OnPurchaseResult.Broadcast(Item, Result);
		return;
	}
	ServerPurchase(UTacContent::Get().GetCatalog().IndexOf(Item));
}

void ATacPlayerController::ServerPurchase_Implementation(uint8 ItemIndex)
{
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	ATacPlayerState* PlayerInfo = GetPlayerState<ATacPlayerState>();
	const UTacItemDefinition* Item = UTacContent::Get().GetCatalog().GetItem(ItemIndex);
	const ETacPurchaseResult Result = GameMode && PlayerInfo && Item ? GameMode->GetEconomy()->Purchase(*PlayerInfo, Item) : ETacPurchaseResult::InvalidItem;
	ClientPurchaseResult(ItemIndex, Result);
}

void ATacPlayerController::ClientPurchaseResult_Implementation(uint8 ItemIndex, ETacPurchaseResult Result)
{
	OnPurchaseResult.Broadcast(UTacContent::Get().GetCatalog().GetItem(ItemIndex), Result);
}

void ATacPlayerController::RequestRefund(const UTacItemDefinition* Item)
{
	ServerRefund(UTacContent::Get().GetCatalog().IndexOf(Item));
}

void ATacPlayerController::ServerRefund_Implementation(uint8 ItemIndex)
{
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	ATacPlayerState* PlayerInfo = GetPlayerState<ATacPlayerState>();
	if (GameMode && PlayerInfo)
	{
		GameMode->GetEconomy()->Refund(*PlayerInfo, UTacContent::Get().GetCatalog().GetItem(ItemIndex));
	}
}

void ATacPlayerController::RequestPreset(int32 PresetIndex)
{
	const TArray<FTacBuyPreset>& Presets = UTacUserSettings::Get().BuyPresets;
	if (!Presets.IsValidIndex(PresetIndex))
	{
		return;
	}
	// Each item is an ordinary purchase. Whatever the funds do not cover is refused one by one, in the player's order.
	for (const FName& ItemName : Presets[PresetIndex].Items)
	{
		if (const UTacItemDefinition* Item = UTacContent::Get().GetCatalog().FindByName(ItemName))
		{
			RequestPurchase(Item);
		}
	}
}

void ATacPlayerController::ServerRequestTeam_Implementation(ETacTeam Team)
{
	if (ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>())
	{
		GameMode->RequestTeam(*this, Team);
	}
}

void ATacPlayerController::ServerSetPlayerName_Implementation(const FString& NewName)
{
	if (AGameModeBase* GameMode = GetWorld()->GetAuthGameMode())
	{
		GameMode->ChangeName(this, NewName.Left(64), true);
	}
}

void ATacPlayerController::ServerSetCosmetics_Implementation(const TArray<FTacSkinChoice>& Choices)
{
	if (ATacPlayerState* Self = GetPlayerState<ATacPlayerState>())
	{
		Self->SetCosmetics(Choices);
	}
}

void ATacPlayerController::ClientRoundCoins_Implementation(uint8 Coins, uint8 Kills)
{
	if (UTacLockerSubsystem* Locker = UTacLockerSubsystem::Get(this))
	{
		Locker->AwardRoundCoins(Coins);
	}
	OnCoinsAwarded.Broadcast(Coins, Kills);
}

void ATacPlayerController::ServerRequestRematch_Implementation()
{
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	// Only in a private game. On a dedicated server the rotation decides.
	if (GameMode && GetNetMode() != NM_DedicatedServer && IsLocalController() && GameMode->GetTacGameState()->GetPhase() == ETacMatchPhase::MatchOver)
	{
		GameMode->RestartMatch();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Feedback
// ---------------------------------------------------------------------------------------------------------------------

void ATacPlayerController::ClientConfirmHit_Implementation(ETacHitRegion Region, bool bKilled)
{
	const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
	USoundBase* Sound = bKilled ? Presentation.EliminationConfirm : (Region == ETacHitRegion::Head ? Presentation.HeadshotConfirm : Presentation.HitConfirm);
	UGameplayStatics::PlaySound2D(this, Sound);
	OnHitConfirmed.Broadcast(Region, bKilled);
}

void ATacPlayerController::ClientDamageTaken_Implementation(FVector_NetQuantize Origin, float HealthLost, float ArmorLost)
{
	if (const ATacCharacter* Body = GetTacCharacter())
	{
		const FVector Direction = (Origin - Body->GetActorLocation()).GetSafeNormal();
		Body->GetViewmodel()->OnDamaged(Body->GetActorRotation().UnrotateVector(Direction), HealthLost + ArmorLost * 0.5f);
	}
	OnDamageTaken.Broadcast(Origin, HealthLost + ArmorLost);
}

void ATacPlayerController::ClientAnnounce_Implementation(FGameplayTag Cue)
{
	UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().FindCue(Cue));
	OnAnnouncement.Broadcast(Cue);
}

void ATacPlayerController::ClientMatchFinished_Implementation()
{
	// Statistics replicate on their own schedule, independent of this call.
	constexpr float Settle = 1.f;
	FTimerHandle Timer;
	GetWorldTimerManager().SetTimer(Timer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const ATacPlayerState* Self = GetPlayerState<ATacPlayerState>();
		const ATacGameState* Match = GetWorld()->GetGameState<ATacGameState>();
		UTacOnlineSubsystem* Online = UGameInstance::GetSubsystem<UTacOnlineSubsystem>(GetGameInstance());
		if (Self && Match && Online)
		{
			Online->RecordFinishedMatch(*Self, *Match);
		}
	}), Settle, false);
}
