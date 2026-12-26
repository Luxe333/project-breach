#include "Match/TacPlayerState.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "Match/TacGameState.h"
#include "Net/UnrealNetwork.h"

ATacPlayerState::ATacPlayerState()
{
	SetNetUpdateFrequency(10.f);
}

void ATacPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacPlayerState, Team);
	DOREPLIFETIME(ATacPlayerState, bAliveInRound);
	DOREPLIFETIME(ATacPlayerState, Stats);
	DOREPLIFETIME_CONDITION(ATacPlayerState, Funds, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(ATacPlayerState, Income, COND_OwnerOnly);
}

ETacSide ATacPlayerState::GetSide() const
{
	const ATacGameState* GameState = GetWorld() ? GetWorld()->GetGameState<ATacGameState>() : nullptr;
	return GameState ? GameState->GetSideOf(Team) : ETacSide::None;
}

int32 ATacPlayerState::GetCombatScore() const
{
	return Stats.Kills * 2 + Stats.Assists + Stats.Objectives * 2 + Stats.Standouts;
}

ATacCharacter* ATacPlayerState::GetTacCharacter() const
{
	return Cast<ATacCharacter>(GetPawn());
}

void ATacPlayerState::SetTeam(ETacTeam InTeam)
{
	Team = InTeam;
	SetIsSpectator(Team == ETacTeam::Spectator);
	ForceNetUpdate();
}

void ATacPlayerState::SetAliveInRound(bool bAlive)
{
	if (bAliveInRound != bAlive)
	{
		bAliveInRound = bAlive;
		ForceNetUpdate();
	}
}

void ATacPlayerState::SetFunds(int32 InFunds)
{
	Funds = InFunds;
	ForceNetUpdate();
}

void ATacPlayerState::ResetMatchStats()
{
	Stats = FTacCombatStats();
	Income = FTacIncome();
	RoundKills = 0;
	RoundDamage = 0.f;
	SetScore(0.f);
}

void ATacPlayerState::SetCosmetics(const TArray<FTacSkinChoice>& Choices)
{
	const UTacItemCatalog& Items = UTacContent::Get().GetCatalog();
	const UTacCosmeticsCatalog& Finishes = UTacContent::Get().GetCosmetics();
	Cosmetics.Reset();
	for (const FTacSkinChoice& Choice : Choices)
	{
		const UTacWeaponDefinition* Weapon = Cast<UTacWeaponDefinition>(Items.GetItem(Choice.Item));
		const UTacSkinDefinition* Skin = Finishes.GetSkin(Choice.Skin);
		if (Weapon && Skin && Skin->Weapon == Weapon && Cosmetics.Num() < Items.Items.Num())
		{
			Cosmetics.RemoveAll([&Choice](const FTacSkinChoice& Entry) { return Entry.Item == Choice.Item; });
			Cosmetics.Add(Choice);
		}
	}
	if (ATacCharacter* Character = GetTacCharacter())
	{
		Character->GetInventory()->RefreshSkins();
	}
}

void ATacPlayerState::RandomizeCosmetics(FRandomStream& Random, float Chance)
{
	const UTacItemCatalog& Items = UTacContent::Get().GetCatalog();
	const UTacCosmeticsCatalog& Finishes = UTacContent::Get().GetCosmetics();
	TArray<FTacSkinChoice> Choices;
	for (int32 Item = 0; Item < Items.Items.Num(); ++Item)
	{
		TArray<uint16, TInlineAllocator<16>> Fitting;
		for (int32 Skin = 0; Skin < Finishes.Skins.Num(); ++Skin)
		{
			if (Finishes.Skins[Skin] && Finishes.Skins[Skin]->Weapon == Items.Items[Item])
			{
				Fitting.Add(static_cast<uint16>(Skin));
			}
		}
		if (Fitting.Num() > 0 && Random.GetFraction() < Chance)
		{
			FTacSkinChoice& Choice = Choices.AddDefaulted_GetRef();
			Choice.Item = static_cast<uint8>(Item);
			Choice.Skin = Fitting[Random.RandRange(0, Fitting.Num() - 1)];
		}
	}
	SetCosmetics(Choices);
}

uint16 ATacPlayerState::GetSkinFor(const UTacWeaponDefinition* Weapon) const
{
	const uint8 Item = UTacContent::Get().GetCatalog().IndexOf(Weapon);
	const FTacSkinChoice* Found = Item != UTacItemCatalog::InvalidIndex ? Cosmetics.FindByPredicate([Item](const FTacSkinChoice& Choice) { return Choice.Item == Item; }) : nullptr;
	return Found ? Found->Skin : UTacCosmeticsCatalog::NoSkin;
}

void ATacPlayerState::CopyProperties(APlayerState* PlayerState)
{
	Super::CopyProperties(PlayerState);
	if (ATacPlayerState* Other = Cast<ATacPlayerState>(PlayerState))
	{
		Other->Team = Team;
		Other->Stats = Stats;
		Other->Funds = Funds;
		Other->Cosmetics = Cosmetics;
	}
}
