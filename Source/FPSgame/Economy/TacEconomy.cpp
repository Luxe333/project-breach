#include "Economy/TacEconomy.h"

#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacInventoryComponent.h"
#include "Components/BoxComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/TacThrowable.h"
#include "FPSgame.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Weapons/TacFirearm.h"

#define LOCTEXT_NAMESPACE "TacEconomy"

ATacBuyZone::ATacBuyZone()
{
	PrimaryActorTick.bCanEverTick = false;
	Zone = CreateDefaultSubobject<UBoxComponent>(TEXT("Zone"));
	Zone->InitBoxExtent(FVector(600., 600., 200.));
	Zone->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Zone->SetCanEverAffectNavigation(false);
	Zone->ShapeColor = FColor(60, 200, 120);
	RootComponent = Zone;
}

bool ATacBuyZone::Contains(const FVector& Location) const
{
	const FVector Local = Zone->GetComponentTransform().InverseTransformPosition(Location);
	const FVector Extent = Zone->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y && FMath::Abs(Local.Z) <= Extent.Z;
}

bool ATacBuyZone::IsInZoneOf(const UWorld* World, const FVector& Location, ETacSide Side)
{
	for (TActorIterator<ATacBuyZone> It(World); It; ++It)
	{
		if (It->Side == Side && It->Contains(Location))
		{
			return true;
		}
	}
	return false;
}

// ---------------------------------------------------------------------------------------------------------------------
// Rules
// ---------------------------------------------------------------------------------------------------------------------

ETacPurchaseResult UTacEconomyComponent::CheckPurchase(const ATacPlayerState* Buyer, const UTacItemDefinition* Item)
{
	if (!Buyer || !Item || Item->Price <= 0)
	{
		return ETacPurchaseResult::InvalidItem;
	}
	const ATacCharacter* Character = Buyer->GetTacCharacter();
	if (!Character || !Character->IsAlive())
	{
		return ETacPurchaseResult::NotAlive;
	}
	const ATacGameState* GameState = Buyer->GetWorld()->GetGameState<ATacGameState>();
	if (!GameState || !GameState->IsBuyPeriod())
	{
		return ETacPurchaseResult::BuyPhaseOver;
	}
	const bool bFreeBuy = GameState->GetPhase() == ETacMatchPhase::Warmup || GameState->IsPractice();
	if (!bFreeBuy && !ATacBuyZone::IsInZoneOf(Buyer->GetWorld(), Character->GetActorLocation(), Character->GetSide()))
	{
		return ETacPurchaseResult::OutsideBuyZone;
	}
	if (!bFreeBuy && !Item->IsAllowedForSide(Character->GetSide()))
	{
		return ETacPurchaseResult::WrongSide;
	}
	if (!Character->GetInventory()->CanCarry(Item, GameState->GetRules().Economy.MaxUtility))
	{
		return ETacPurchaseResult::CannotCarry;
	}
	if (!bFreeBuy && Buyer->GetFunds() < Item->Price)
	{
		return ETacPurchaseResult::InsufficientFunds;
	}
	return ETacPurchaseResult::Success;
}

FText UTacEconomyComponent::DescribeResult(ETacPurchaseResult Result)
{
	switch (Result)
	{
	case ETacPurchaseResult::Success:			return LOCTEXT("Success", "Purchased");
	case ETacPurchaseResult::NotAlive:			return LOCTEXT("NotAlive", "Not deployed");
	case ETacPurchaseResult::BuyPhaseOver:		return LOCTEXT("PhaseOver", "Requisition closed");
	case ETacPurchaseResult::OutsideBuyZone:	return LOCTEXT("Outside", "Return to your staging area");
	case ETacPurchaseResult::WrongSide:			return LOCTEXT("WrongSide", "Not available to your side");
	case ETacPurchaseResult::CannotCarry:		return LOCTEXT("CannotCarry", "Already equipped");
	case ETacPurchaseResult::InsufficientFunds:	return LOCTEXT("Funds", "Not enough scrip");
	default:									return LOCTEXT("Invalid", "Unavailable");
	}
}

int32 UTacEconomyComponent::ComputeRoundIncome(const FTacEconomyRules& Rules, const FTacRoundIncomeQuery& Query)
{
	if (Query.bWon)
	{
		int32 Income = Rules.RoundWinReward;
		Income += Query.Reason == ETacRoundEndReason::BreachCompleted ? Rules.BreachWinBonus : 0;
		Income += Query.Reason == ETacRoundEndReason::BreachPurged ? Rules.PurgeWinBonus : 0;
		return Income;
	}

	if (Rules.bNoIncomeForTimeoutSurvivors && Query.bAttacker && Query.bSurvived && Query.Reason == ETacRoundEndReason::TimeExpired)
	{
		return 0;
	}
	int32 Income = Rules.GetLossReward(Query.ConsecutiveLosses);
	if (Query.bAttacker && Query.bCoreWasSeated)
	{
		Income += Rules.SeatedLossBonus;
	}
	return Income;
}

// ---------------------------------------------------------------------------------------------------------------------
// Transactions
// ---------------------------------------------------------------------------------------------------------------------

ATacGameMode* UTacEconomyComponent::GetGameMode() const
{
	return CastChecked<ATacGameMode>(GetOwner());
}

const FTacEconomyRules& UTacEconomyComponent::GetRules() const
{
	return GetGameMode()->GetRules().Economy;
}

ETacPurchaseResult UTacEconomyComponent::Purchase(ATacPlayerState& Buyer, const UTacItemDefinition* Item)
{
	const ETacPurchaseResult Result = CheckPurchase(&Buyer, Item);
	if (Result != ETacPurchaseResult::Success)
	{
		return Result;
	}

	ATacCharacter* Character = Buyer.GetTacCharacter();
	UTacInventoryComponent* Inventory = Character->GetInventory();
	UTacHealthComponent* Health = Character->GetHealth();

	FTacPurchaseRecord Record;
	Record.Item = Item;
	Record.Buyer = &Buyer;
	Record.PreviousArmor = Health->GetArmor();
	Record.bPreviousHelmet = Health->HasHelmet();

	if (const UTacGearDefinition* Gear = Cast<UTacGearDefinition>(Item))
	{
		if (Gear->GearType == ETacGearType::PurgeKit)
		{
			Inventory->SetPurgeKit(true);
		}
		else
		{
			Health->GiveArmor(Gear->GearType == ETacGearType::VestAndHelmet);
		}
	}
	else if (const UTacWeaponDefinition* Weapon = Cast<UTacWeaponDefinition>(Item))
	{
		if (!Inventory->GiveWeapon(Weapon))
		{
			return ETacPurchaseResult::CannotCarry;
		}
		if (Weapon->Slot == ETacEquipSlot::Primary || Weapon->Slot == ETacEquipSlot::Sidearm)
		{
			Inventory->EquipBest();
		}
	}

	const ATacGameState* GameState = GetGameMode()->GetTacGameState();
	if (GameState->GetPhase() != ETacMatchPhase::Warmup && !GameState->IsPractice())
	{
		Buyer.SetFunds(Buyer.GetFunds() - Item->Price);
		Buyer.EditIncome().Spent += Item->Price;
		Records.Add(Record);
	}
	UE_LOG(LogTacEconomy, Verbose, TEXT("%s bought %s for %d, %d left"), *Buyer.GetPlayerName(), *Item->GetName(), Item->Price, Buyer.GetFunds());
	return ETacPurchaseResult::Success;
}

bool UTacEconomyComponent::Refund(ATacPlayerState& Buyer, const UTacItemDefinition* Item)
{
	// Only during staging: once the round is live, equipment may already have been used.
	ATacCharacter* Character = Buyer.GetTacCharacter();
	if (!Item || !Character || !Character->IsAlive() || GetGameMode()->GetTacGameState()->GetPhase() != ETacMatchPhase::Staging)
	{
		return false;
	}
	const int32 Index = Records.FindLastByPredicate([&Buyer, Item](const FTacPurchaseRecord& Record)
	{
		return Record.Buyer == &Buyer && Record.Item == Item;
	});
	if (Index == INDEX_NONE)
	{
		return false;
	}

	UTacInventoryComponent* Inventory = Character->GetInventory();
	if (const UTacGearDefinition* Gear = Cast<UTacGearDefinition>(Item))
	{
		if (Gear->GearType == ETacGearType::PurgeKit)
		{
			Inventory->SetPurgeKit(false);
		}
		else
		{
			Character->GetHealth()->SetVitals(UTacHealthComponent::MaxHealth, Records[Index].PreviousArmor, Records[Index].bPreviousHelmet);
		}
	}
	else
	{
		ATacWeapon* Weapon = Inventory->FindByDefinition(Item);
		if (!Weapon)
		{
			return false;	// Given away in the meantime.
		}
		ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
		if (Throwable && Throwable->GetCount() > 1)
		{
			Throwable->AddCount(-1);
			Inventory->OnChanged.Broadcast();
		}
		else
		{
			Inventory->RemoveWeapon(Weapon);
			if (Item->Slot == ETacEquipSlot::Sidearm)
			{
				Inventory->GiveWeapon(UTacContent::Get().GetCatalog().StartingSidearm);
			}
			Inventory->EquipBest();
		}
	}

	Records.RemoveAt(Index);
	Buyer.SetFunds(Buyer.GetFunds() + Item->Price);
	Buyer.EditIncome().Spent -= Item->Price;
	return true;
}

void UTacEconomyComponent::GrantFunds(ATacPlayerState& Player, int32 Amount)
{
	Player.SetFunds(FMath::Clamp(Player.GetFunds() + Amount, 0, GetRules().MaxFunds));
}

void UTacEconomyComponent::ResetFunds(int32 Amount)
{
	Losses[0] = 0;
	Losses[1] = 0;
	Records.Reset();
	for (APlayerState* PlayerState : GetGameMode()->GetTacGameState()->PlayerArray)
	{
		if (ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState))
		{
			Player->SetFunds(Amount);
		}
	}
}

void UTacEconomyComponent::BeginRound()
{
	Records.Reset();
	for (APlayerState* PlayerState : GetGameMode()->GetTacGameState()->PlayerArray)
	{
		if (ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState))
		{
			Player->EditIncome() = FTacIncome();
		}
	}
}

void UTacEconomyComponent::AwardElimination(ATacPlayerState& Killer, const UTacItemDefinition* Item)
{
	const int32 Amount = Item ? Item->EliminationReward : 0;
	Killer.EditIncome().CombatReward += Amount;
	GrantFunds(Killer, Amount);
}

void UTacEconomyComponent::AwardAssist(ATacPlayerState& Player)
{
	Player.EditIncome().CombatReward += GetRules().AssistReward;
	GrantFunds(Player, GetRules().AssistReward);
}

void UTacEconomyComponent::AwardObjective(ATacPlayerState& Player, int32 Amount)
{
	Player.EditIncome().ObjectiveReward += Amount;
	GrantFunds(Player, Amount);
}

void UTacEconomyComponent::PenalizeTeamKill(ATacPlayerState& Killer)
{
	Killer.EditIncome().CombatReward -= GetRules().TeamKillPenalty;
	GrantFunds(Killer, -GetRules().TeamKillPenalty);
}

void UTacEconomyComponent::PayRoundIncome(ETacTeam Winner, ETacRoundEndReason Reason, bool bCoreWasSeated)
{
	if (!Tac::IsPlayingTeam(Winner))
	{
		return;
	}
	const int32 WinnerIndex = Tac::TeamIndex(Winner);
	// A win takes one step off the loss ladder instead of wiping it, so a single lucky round does not ruin a comeback.
	Losses[WinnerIndex] = FMath::Max(0, Losses[WinnerIndex] - 1);
	Losses[1 - WinnerIndex] = FMath::Min(GetRules().LossRewards.Num(), Losses[1 - WinnerIndex] + 1);

	const ATacGameState* GameState = GetGameMode()->GetTacGameState();
	for (APlayerState* PlayerState : GameState->PlayerArray)
	{
		ATacPlayerState* Player = Cast<ATacPlayerState>(PlayerState);
		if (!Player || !Tac::IsPlayingTeam(Player->GetTeam()))
		{
			continue;
		}
		FTacRoundIncomeQuery Query;
		Query.bWon = Player->GetTeam() == Winner;
		Query.bSurvived = Player->IsAliveInRound();
		Query.bAttacker = Player->GetTeam() == GameState->GetAttackingTeam();
		Query.bCoreWasSeated = bCoreWasSeated;
		Query.ConsecutiveLosses = Losses[Tac::TeamIndex(Player->GetTeam())];
		Query.Reason = Reason;

		const int32 Income = ComputeRoundIncome(GetRules(), Query);
		Player->EditIncome().RoundReward += Income;
		GrantFunds(*Player, Income);
	}
}

#undef LOCTEXT_NAMESPACE
