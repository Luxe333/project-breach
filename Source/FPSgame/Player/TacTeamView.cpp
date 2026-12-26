#include "Player/TacTeamView.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"
#include "Weapons/TacWeapon.h"

UTacTeamViewComponent::UTacTeamViewComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UTacTeamViewComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UTacTeamViewComponent, Teammates, COND_OwnerOnly);
}

void UTacTeamViewComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		GetWorld()->GetTimerManager().SetTimer(RefreshTimer, this, &UTacTeamViewComponent::Refresh, 0.2f, true);
	}
}

const FTacTeammateInfo* UTacTeamViewComponent::Find(const ATacPlayerState* Player) const
{
	return Teammates.FindByPredicate([Player](const FTacTeammateInfo& Info) { return Info.Player == Player; });
}

void UTacTeamViewComponent::Refresh()
{
	const APlayerController* Controller = CastChecked<APlayerController>(GetOwner());
	const ATacPlayerState* Self = Controller->GetPlayerState<ATacPlayerState>();
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	TArray<FTacTeammateInfo> Fresh;
	if (Self && GameState && Tac::IsPlayingTeam(Self->GetTeam()))
	{
		const UTacItemCatalog& Catalog = UTacContent::Get().GetCatalog();
		for (ATacPlayerState* Player : GameState->GetTeamPlayers(Self->GetTeam()))
		{
			FTacTeammateInfo& Info = Fresh.AddDefaulted_GetRef();
			Info.Player = Player;
			Info.Funds = Player->GetFunds();
			const ATacCharacter* Character = Player->GetTacCharacter();
			if (!Character || !Character->IsAlive())
			{
				continue;
			}
			const UTacInventoryComponent* Inventory = Character->GetInventory();
			Info.Health = static_cast<uint8>(Character->GetHealth()->GetHealth());
			Info.Armor = static_cast<uint8>(Character->GetHealth()->GetArmor());
			Info.bHelmet = Character->GetHealth()->HasHelmet();
			Info.bPurgeKit = Inventory->HasPurgeKit();
			Info.bHasCore = Inventory->FindInSlot(ETacEquipSlot::Device) != nullptr;
			Info.UtilityCount = static_cast<uint8>(Inventory->GetUtilityCount());
			const ATacWeapon* Best = Inventory->FindInSlot(ETacEquipSlot::Primary);
			Best = Best ? Best : Inventory->FindInSlot(ETacEquipSlot::Sidearm);
			Info.WeaponIndex = Best ? Catalog.IndexOf(Best->GetDefinition()) : UTacItemCatalog::InvalidIndex;
		}
	}
	if (Fresh != Teammates)
	{
		Teammates = MoveTemp(Fresh);
		OnChanged.Broadcast();
	}
}

void UTacTeamViewComponent::OnRep_Teammates()
{
	OnChanged.Broadcast();
}
