#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TacTeamView.generated.h"

class ATacPlayerState;

/** What a player may know about one member of their own team. */
USTRUCT(BlueprintType)
struct FTacTeammateInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	TObjectPtr<ATacPlayerState> Player;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	uint8 Health = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	uint8 Armor = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	bool bHelmet = false;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	bool bPurgeKit = false;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	bool bHasCore = false;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	int32 Funds = 0;

	/** Catalog index of the best weapon, 255 = none. */
	UPROPERTY(BlueprintReadOnly, Category = "Team")
	uint8 WeaponIndex = 255;

	UPROPERTY(BlueprintReadOnly, Category = "Team")
	uint8 UtilityCount = 0;

	bool operator==(const FTacTeammateInfo& Other) const = default;
};

DECLARE_MULTICAST_DELEGATE(FTacTeamViewChangedSignature);

/**
 * Private information about the player's own team: vitals, funds and equipment.
 *
 * It lives on the player controller, which exists only on the server and on its owner. Opponents' health and money are
 * therefore not hidden by the HUD, they are simply never sent.
 */
UCLASS()
class FPSGAME_API UTacTeamViewComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UTacTeamViewComponent();

	const TArray<FTacTeammateInfo>& GetTeammates() const { return Teammates; }
	const FTacTeammateInfo* Find(const ATacPlayerState* Player) const;

	FTacTeamViewChangedSignature OnChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;

private:
	void Refresh();

	UFUNCTION()
	void OnRep_Teammates();

	UPROPERTY(ReplicatedUsing = OnRep_Teammates)
	TArray<FTacTeammateInfo> Teammates;

	FTimerHandle RefreshTimer;
};
