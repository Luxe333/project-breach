#pragma once

#include "Widgets/TacWidget.h"
#include "TacHudElement.generated.h"

struct FTacKillEvent;
struct FTacTeammateInfo;

/** Everything a HUD element may look at, gathered once per frame. Any pointer may be null between rounds or while joining. */
struct FTacHudContext
{
	ATacPlayerController* Controller = nullptr;
	ATacGameState* Match = nullptr;
	ATacPlayerState* Self = nullptr;

	/** Whose eyes the screen shows: the player's own character or a spectated team-mate. */
	ATacCharacter* Viewed = nullptr;

	/** Private data about the viewed player if they are a team-mate. Their exact vitals are not replicated otherwise. */
	const FTacTeammateInfo* ViewedInfo = nullptr;

	ETacTeam Team = ETacTeam::None;
	ETacSide Side = ETacSide::None;
	bool bSpectating = false;
	bool bAlive = false;
	bool bMenuOpen = false;
};

/** One cluster of the in-game HUD. Refreshed by the overlay, so the whole HUD ticks exactly once per frame. */
UCLASS(Abstract)
class FPSGAMEUI_API UTacHudElement : public UTacWidget
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) {}

protected:
	virtual void NativeOnInitialized() override
	{
		Super::NativeOnInitialized();
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	/** HUD elements never react to the mouse, not even while a menu shows the cursor. */
	void ShowElement(bool bShown)
	{
		const ESlateVisibility Wanted = bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		if (GetVisibility() != Wanted)
		{
			SetVisibility(Wanted);
		}
	}
};
