#pragma once

#include "Widgets/TacWidget.h"
#include "TacPauseMenu.generated.h"

class UTacButton;
class UTacSettingsScreen;

/** Menu during a match. The match goes on: this is a multiplayer game. */
UCLASS()
class FPSGAMEUI_API UTacPauseMenu : public UTacWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClosed;

	void Open();
	void ShowSettings();
	/** Settings return to the menu, the menu closes. */
	void Back();

protected:
	virtual UWidget* Build() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UWidget> Menu;

	UPROPERTY(Transient)
	TObjectPtr<UTacSettingsScreen> Settings;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Status;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> SwitchTeam;
};
