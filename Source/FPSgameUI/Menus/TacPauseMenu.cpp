#include "Menus/TacPauseMenu.h"

#include "Kismet/KismetSystemLibrary.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Match/TacTravel.h"
#include "Menus/TacSettingsScreen.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacProjectSettings.h"
#include "Widgets/TacControls.h"

#define LOCTEXT_NAMESPACE "TacPause"

UWidget* UTacPauseMenu::Build()
{
	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, MakeText(UTacProjectSettings::Get().GameTitle, ETacFont::Display, 28.f));
	Status = MakeText(FText::GetEmpty(), ETacFont::Body, 12.f, TacStyle::TextDim);
	Add(Column, Status, FMargin(0.f, 2.f, 0.f, 20.f));

	const auto AddButton = [this, Column](const FText& Label, TFunction<void()> Action)
	{
		UTacButton* Button = Make<UTacButton>();
		Button->SetLabel(Label);
		Button->OnPressed = MoveTemp(Action);
		Add(Column, Button, FMargin(0.f, 0.f, 0.f, 5.f));
		return Button;
	};
	AddButton(LOCTEXT("Resume", "RESUME"), [this]() { OnClosed(); });
	SwitchTeam = AddButton(LOCTEXT("Switch", "SWITCH TEAM"), [this]()
	{
		ATacPlayerController* Controller = GetMatchController();
		const ATacPlayerState* Self = GetMatchPlayer();
		if (Controller && Self)
		{
			Controller->ServerRequestTeam(Tac::IsPlayingTeam(Self->GetTeam()) ? Tac::OtherTeam(Self->GetTeam()) : ETacTeam::One);
			OnClosed();
		}
	});
	AddButton(LOCTEXT("Spectate", "SPECTATE"), [this]()
	{
		if (ATacPlayerController* Controller = GetMatchController())
		{
			Controller->ServerRequestTeam(ETacTeam::Spectator);
			OnClosed();
		}
	});
	AddButton(LOCTEXT("Settings", "SETTINGS"), [this]() { ShowSettings(); });
	AddButton(LOCTEXT("Leave", "LEAVE MATCH"), [this]() { TacTravel::ToMenu(this); });
	AddButton(LOCTEXT("Quit", "QUIT TO DESKTOP"), [this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); });
	Menu = MakeSized(MakePlate(Column, TacStyle::PlateSolid, FMargin(30.f, 26.f)), 400.f, 0.f);

	Settings = Make<UTacSettingsScreen>();
	Settings->OnClosed = [this]() { Back(); };

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Stretch(Canvas, MakeRule(1.f, 1.f, TacStyle::Scrim));
	Place(Canvas, Menu, FVector2D(0.0, 0.5), FVector2D(0.0, 0.5), FVector2D(120.0, 0.0));
	Place(Canvas, Settings, FVector2D(0.5, 0.5), FVector2D(0.5, 0.5), FVector2D::ZeroVector);
	return Canvas;
}

void UTacPauseMenu::Open()
{
	SetShown(*Menu, true);
	SetShown(*Settings, false);
	const ATacGameState* Match = GetMatchState();
	const ATacPlayerState* Self = GetMatchPlayer();
	if (Match && Self)
	{
		Status->SetText(Match->IsPractice() ? LOCTEXT("PracticeStatus", "Practice")
			: FText::Format(LOCTEXT("Status", "{0}, {1} : {2}"), TacStyle::GetSideName(Match->GetSideOf(Self->GetTeam())), Match->GetScore(Self->GetTeam()), Match->GetScore(Tac::OtherTeam(Self->GetTeam()))));
		SwitchTeam->SetLabel(Tac::IsPlayingTeam(Self->GetTeam()) ? LOCTEXT("SwitchTeam", "SWITCH TEAM") : LOCTEXT("JoinTeam", "JOIN A TEAM"));
		SwitchTeam->SetInteractive(!Match->IsPractice());
	}
}

void UTacPauseMenu::ShowSettings()
{
	SetShown(*Menu, false);
	SetShown(*Settings, true);
	Settings->Open();
}

void UTacPauseMenu::Back()
{
	if (Settings->GetVisibility() != ESlateVisibility::Collapsed)
	{
		Settings->Commit();
		Open();
	}
	else
	{
		OnClosed();
	}
}

#undef LOCTEXT_NAMESPACE
