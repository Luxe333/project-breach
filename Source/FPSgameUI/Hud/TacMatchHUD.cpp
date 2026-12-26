#include "Hud/TacMatchHUD.h"

#include "Blueprint/UserWidget.h"
#include "Character/TacCharacter.h"
#include "Core/TacContent.h"
#include "Core/TacGameplayTags.h"
#include "Cosmetics/TacCosmetics.h"
#include "Kismet/GameplayStatics.h"
#include "Economy/TacEconomy.h"
#include "Engine/World.h"
#include "Hud/TacCentrePanel.h"
#include "Hud/TacHudOverlay.h"
#include "Hud/TacKillFeed.h"
#include "Hud/TacReticle.h"
#include "Match/TacGameState.h"
#include "Match/TacMatchFormat.h"
#include "Match/TacPlayerState.h"
#include "Menus/TacPauseMenu.h"
#include "Menus/TacRoundReport.h"
#include "Menus/TacScoreboard.h"
#include "Menus/TacSupplyMenu.h"
#include "Objectives/TacObjectiveSite.h"
#include "Player/TacPlayerController.h"
#include "Style/TacStyle.h"

#define LOCTEXT_NAMESPACE "TacMatchHUD"

namespace
{
	/** Stacking order on the viewport. */
	enum ELayer : int32
	{
		LayerOverlay = 0,
		LayerReport = 10,
		LayerScoreboard = 20,
		LayerMenu = 30
	};
}

ATacMatchHUD::ATacMatchHUD()
{
	PrimaryActorTick.bCanEverTick = true;
}

ATacPlayerController* ATacMatchHUD::GetController() const
{
	return Cast<ATacPlayerController>(GetOwningPlayerController());
}

void ATacMatchHUD::BeginPlay()
{
	Super::BeginPlay();
	ATacPlayerController* Controller = GetController();
	if (!Controller || !Controller->IsLocalController())
	{
		return;
	}

	const auto Create = [Controller]<typename T>(TObjectPtr<T>& Target, int32 Layer, bool bVisible)
	{
		Target = CreateWidget<T>(Controller);
		Target->AddToPlayerScreen(Layer);
		if (!bVisible)
		{
			Target->SetVisibility(ESlateVisibility::Collapsed);
		}
	};
	Create(Overlay, LayerOverlay, true);
	Create(Report, LayerReport, false);
	Create(Scoreboard, LayerScoreboard, false);
	Create(Supply, LayerMenu, false);
	Create(Pause, LayerMenu, false);
	Pause->OnClosed = [this]() { CloseScreen(); };
	Report->OnClosed = [this]() { CloseScreen(); };

	Controller->OnHitConfirmed.AddUObject(this, &ATacMatchHUD::HandleHit);
	Controller->OnDamageTaken.AddUObject(this, &ATacMatchHUD::HandleDamage);
	Controller->OnAnnouncement.AddUObject(this, &ATacMatchHUD::HandleAnnouncement);
	Controller->OnPurchaseResult.AddUObject(this, &ATacMatchHUD::HandlePurchase);
	Controller->OnBuyMenuKey.AddUObject(this, &ATacMatchHUD::HandleSupplyKey);
	Controller->OnScoreboardKey.AddUObject(this, &ATacMatchHUD::HandleScoreboardKey);
	Controller->OnPauseKey.AddUObject(this, &ATacMatchHUD::HandlePauseKey);
	Controller->OnCoinsAwarded.AddUObject(this, &ATacMatchHUD::HandleCoins);
	BindMatch();
}

void ATacMatchHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	for (UUserWidget* Widget : TArray<UUserWidget*>{ Overlay, Report, Scoreboard, Supply, Pause })
	{
		if (Widget)
		{
			Widget->RemoveFromParent();
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ATacMatchHUD::BindMatch()
{
	ATacGameState* Match = GetWorld()->GetGameState<ATacGameState>();
	if (!Match || BoundMatch == Match)
	{
		return;
	}
	BoundMatch = Match;
	Match->OnPhaseChanged.AddUObject(this, &ATacMatchHUD::HandlePhase);
	Match->OnRoundResult.AddUObject(this, &ATacMatchHUD::HandleRoundResult);
	Match->OnKill.AddUObject(this, &ATacMatchHUD::HandleKill);
	HandlePhase(Match->GetPhase());
}

void ATacMatchHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Overlay)
	{
		return;
	}
	if (!BoundMatch.IsValid())
	{
		BindMatch();
	}
	if (Screen == ETacScreen::Supply && !CanSupply())
	{
		CloseScreen();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------------------------------------------------

bool ATacMatchHUD::CanSupply() const
{
	const ATacPlayerController* Controller = GetController();
	const ATacGameState* Match = BoundMatch.Get();
	const ATacCharacter* Own = Controller ? Controller->GetTacCharacter() : nullptr;
	if (!Match || !Own || !Own->IsAlive() || !Match->IsBuyPeriod())
	{
		return false;
	}
	return Match->IsPractice() || Match->GetPhase() == ETacMatchPhase::Warmup || ATacBuyZone::IsInZoneOf(GetWorld(), Own->GetActorLocation(), Own->GetSide());
}

void ATacMatchHUD::OpenScreen(ETacScreen NewScreen)
{
	ATacPlayerController* Controller = GetController();
	if (!Controller || !Overlay || NewScreen == Screen)
	{
		return;
	}
	Screen = NewScreen;
	const auto Show = [](UUserWidget* Widget, bool bShow) { Widget->SetVisibility(bShow ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); };
	Show(Supply, Screen == ETacScreen::Supply);
	Show(Pause, Screen == ETacScreen::Pause);
	Overlay->SetReduced(Screen == ETacScreen::Pause || Screen == ETacScreen::Result);
	if (Screen != ETacScreen::Result)
	{
		Report->Hide();
	}

	Controller->SetMenuOpen(Screen != ETacScreen::None, Screen == ETacScreen::Supply);
	switch (Screen)
	{
	case ETacScreen::Supply:	Supply->Open(); break;
	case ETacScreen::Pause:		Pause->Open(); break;
	default:					break;
	}
}

void ATacMatchHUD::HandleSupplyKey(bool bPressed)
{
	if (Screen == ETacScreen::Supply)
	{
		CloseScreen();
	}
	else if (Screen == ETacScreen::None)
	{
		if (CanSupply())
		{
			OpenScreen(ETacScreen::Supply);
		}
		else if (const ATacPlayerState* Self = GetController()->GetPlayerState<ATacPlayerState>(); Self && BoundMatch.IsValid())
		{
			// Say why instead of doing nothing.
			const ETacPurchaseResult Reason = !Self->IsAliveInRound() ? ETacPurchaseResult::NotAlive
				: (BoundMatch->IsBuyPeriod() ? ETacPurchaseResult::OutsideBuyZone : ETacPurchaseResult::BuyPhaseOver);
			Overlay->GetCentre()->Announce(LOCTEXT("SupplyClosed", "SUPPLY CLOSED"), UTacEconomyComponent::DescribeResult(Reason), TacStyle::TextDim, 1.6f);
		}
	}
}

void ATacMatchHUD::HandlePauseKey(bool bPressed)
{
	if (Screen == ETacScreen::Supply)
	{
		CloseScreen();
	}
	else if (Screen == ETacScreen::Pause)
	{
		Pause->Back();
	}
	else
	{
		OpenScreen(ETacScreen::Pause);
	}
}

void ATacMatchHUD::HandleScoreboardKey(bool bPressed)
{
	bScoreboardHeld = bPressed;
	if (Screen != ETacScreen::Result)
	{
		Scoreboard->SetVisibility(bPressed ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void ATacMatchHUD::TacScreen(const FString& Name)
{
	if (!Overlay)
	{
		return;
	}
	HandleScoreboardKey(Name == TEXT("scores"));
	if (Name == TEXT("supply"))
	{
		OpenScreen(ETacScreen::Supply);
	}
	else if (Name == TEXT("pause") || Name == TEXT("settings"))
	{
		OpenScreen(ETacScreen::Pause);
		if (Name == TEXT("settings"))
		{
			Pause->ShowSettings();
		}
	}
	else if (Name == TEXT("result"))
	{
		OpenScreen(ETacScreen::Result);
		Report->ShowMatch();
	}
	else
	{
		CloseScreen();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Controller events
// ---------------------------------------------------------------------------------------------------------------------

void ATacMatchHUD::HandleCoins(int32 Coins, int32 Kills)
{
	Report->ShowCoins(Coins, Kills);
	UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetCosmetics().CoinSound, 0.8f);
}

void ATacMatchHUD::HandleHit(ETacHitRegion Region, bool bKilled)
{
	Overlay->GetReticle()->ShowHit(Region, bKilled);
}

void ATacMatchHUD::HandleDamage(const FVector& Origin, float Amount)
{
	Overlay->GetReticle()->ShowDamage(Origin, Amount);
}

void ATacMatchHUD::HandlePurchase(const UTacItemDefinition* Item, ETacPurchaseResult Result)
{
	Supply->ShowResult(Item, Result);
}

void ATacMatchHUD::HandleAnnouncement(const FGameplayTag& Cue)
{
	UTacCentrePanel* Centre = Overlay->GetCentre();
	const ATacGameState* Match = BoundMatch.Get();
	if (!Match)
	{
		return;
	}
	const ATacPlayerState* Self = GetController()->GetPlayerState<ATacPlayerState>();
	const ETacSide Side = Self ? Match->GetSideOf(Self->GetTeam()) : ETacSide::None;

	if (Cue == TacTags::Announce_RoundStart)
	{
		Centre->Announce(FText::Format(LOCTEXT("Round", "ROUND {0}"), Match->GetRoundNumber()), TacStyle::GetSideName(Side), TacStyle::GetSideColor(Side), 2.f);
	}
	else if (Cue == TacTags::Announce_CoreSeated)
	{
		const ATacObjectiveSite* Site = ATacObjectiveSite::FindById(GetWorld(), Match->GetCoreStatus().SiteId);
		Centre->Announce(LOCTEXT("Seated", "CORE SEATED"), Site ? Site->GetDisplayName() : FText::GetEmpty(), TacStyle::Amber);
	}
	else if (Cue == TacTags::Announce_CorePurged)
	{
		Centre->Announce(LOCTEXT("Purged", "CORE PURGED"), FText::GetEmpty(), TacStyle::Good);
	}
	else if (Cue == TacTags::Announce_CoreDropped)
	{
		Centre->Announce(LOCTEXT("Dropped", "CORE DROPPED"), LOCTEXT("DroppedDetail", "Recover it"), TacStyle::Amber, 2.2f);
	}
	else if (Cue == TacTags::Announce_TenSeconds)
	{
		Centre->Announce(LOCTEXT("Ten", "10 SECONDS"), FText::GetEmpty(), TacStyle::Danger, 1.4f);
	}
	else if (Cue == TacTags::Announce_Halftime)
	{
		// The same break is used before overtime, which starts on the sides regulation ended on.
		const int32 NextRound = Match->GetRoundNumber() + 1;
		const bool bAttackNext = Self && TacMatchFormat::GetAttackers(Match->GetRules(), NextRound) == Self->GetTeam();
		const ETacSide Next = bAttackNext ? ETacSide::Attack : ETacSide::Defense;
		Centre->Announce(TacMatchFormat::IsOvertime(Match->GetRules(), NextRound) ? LOCTEXT("Overtime", "OVERTIME") : LOCTEXT("Halftime", "HALF-TIME"),
			FText::Format(LOCTEXT("PlayAs", "You play {0}"), TacStyle::GetSideName(Next)), TacStyle::GetSideColor(Next), 5.f);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Match events
// ---------------------------------------------------------------------------------------------------------------------

void ATacMatchHUD::HandlePhase(ETacMatchPhase Phase)
{
	if (Phase == ETacMatchPhase::Staging || Phase == ETacMatchPhase::Warmup)
	{
		Overlay->GetKillFeed()->Clear();
		Report->Hide();
		if (Screen == ETacScreen::Result)
		{
			CloseScreen();
		}
	}
	else if (Phase == ETacMatchPhase::MatchOver)
	{
		Scoreboard->SetVisibility(ESlateVisibility::Collapsed);
		OpenScreen(ETacScreen::Result);
		Report->ShowMatch();
	}
}

void ATacMatchHUD::HandleRoundResult(const FTacRoundResult& Result)
{
	if (Screen != ETacScreen::Result)
	{
		Report->ShowRound(Result);
	}
}

void ATacMatchHUD::HandleKill(const FTacKillEvent& Event)
{
	Overlay->GetKillFeed()->Push(Event);
}

#undef LOCTEXT_NAMESPACE
