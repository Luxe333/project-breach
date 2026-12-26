#include "Hud/TacReplayHUD.h"

#include "Character/TacCharacter.h"
#include "GameFramework/PlayerState.h"
#include "Player/TacReplayController.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacReplay"

UWidget* UTacReplayOverlay::Build()
{
	Name = MakeText(FText::GetEmpty(), ETacFont::Display, 24.f);
	Clock = MakeText(FText::GetEmpty(), ETacFont::Display, 18.f, TacStyle::TextDim, ETextJustify::Right);
	Progress = Make<UTacGauge>();
	Progress->Setup(660.f, 5.f, 1);

	UHorizontalBox* Head = Make<UHorizontalBox>();
	Add(Head, MakeText(LOCTEXT("Replay", "REPLAY"), ETacFont::Label, 9.f, TacStyle::Amber), FMargin(0.f, 0.f, 14.f, 0.f));
	Add(Head, Name, FMargin(), VAlign_Center, 1.f);
	Add(Head, Clock);
	UVerticalBox* Column = Make<UVerticalBox>();
	Add(Column, Head);
	Add(Column, Progress, FMargin(0.f, 6.f, 0.f, 8.f));
	Add(Column, MakeText(LOCTEXT("Keys", "Mouse buttons: other player    Space: free camera    P: pause    Arrow keys: 10 s    Esc: menu"), ETacFont::Body, 11.f, TacStyle::TextDim), FMargin(), HAlign_Center);

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Place(Canvas, MakeSized(MakePlate(Column, TacStyle::Plate, FMargin(20.f, 12.f)), 700.f, 0.f), FVector2D(0.5, 1.0), FVector2D(0.5, 1.0), FVector2D(0.0, -32.0));
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Canvas;
}

void UTacReplayOverlay::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ATacReplayController* Controller = GetOwningPlayer<ATacReplayController>();
	if (!Controller)
	{
		return;
	}
	const ATacCharacter* Followed = Controller->GetFollowed();
	Name->SetText(Followed && Followed->GetPlayerState() ? FText::FromString(Followed->GetPlayerState()->GetPlayerName()) : LOCTEXT("Free", "Free camera"));
	Name->SetColorAndOpacity(FSlateColor(Followed ? TacStyle::GetSideColor(Followed->GetSide()) : TacStyle::Text));
	const float Length = FMath::Max(Controller->GetReplayLength(), 0.1f);
	const FText Time = FText::Format(LOCTEXT("Time", "{0} / {1}"), FText::AsTimespan(FTimespan::FromSeconds(FMath::FloorToInt(Controller->GetReplayTime()))), FText::AsTimespan(FTimespan::FromSeconds(FMath::FloorToInt(Length))));
	Clock->SetText(Controller->IsReplayPaused() ? FText::Format(LOCTEXT("Paused", "PAUSED   {0}"), Time) : Time);
	Progress->SetFraction(Controller->GetReplayTime() / Length);
}

void ATacReplayHUD::BeginPlay()
{
	Super::BeginPlay();
	if (APlayerController* Controller = GetOwningPlayerController(); Controller && Controller->IsLocalController())
	{
		Overlay = CreateWidget<UTacReplayOverlay>(Controller);
		Overlay->AddToPlayerScreen(0);
	}
}

void ATacReplayHUD::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Overlay)
	{
		Overlay->RemoveFromParent();
	}
	Super::EndPlay(EndPlayReason);
}

#undef LOCTEXT_NAMESPACE
