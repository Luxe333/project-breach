#include "Hud/TacHudOverlay.h"

#include "Character/TacCharacter.h"
#include "Hud/TacCentrePanel.h"
#include "Hud/TacCrewList.h"
#include "Hud/TacKillFeed.h"
#include "Hud/TacLoadoutRail.h"
#include "Hud/TacMarkers.h"
#include "Hud/TacMatchStrip.h"
#include "Hud/TacReticle.h"
#include "Hud/TacVitalsPanel.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacPlayerController.h"
#include "Player/TacTeamView.h"
#include "Settings/TacUserSettings.h"

#define LOCTEXT_NAMESPACE "TacOverlay"

void UTacHudOverlay::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

UWidget* UTacHudOverlay::Build()
{
	Markers = Make<UTacMarkers>();
	Reticle = Make<UTacReticle>();
	Strip = Make<UTacMatchStrip>();
	Vitals = Make<UTacVitalsPanel>();
	Rail = Make<UTacLoadoutRail>();
	Crew = Make<UTacCrewList>();
	KillFeed = Make<UTacKillFeed>();
	Centre = Make<UTacCentrePanel>();
	Elements = { Markers, Reticle, Strip, Vitals, Rail, Crew, KillFeed, Centre };

	SpectatorName = MakeText(FText::GetEmpty(), ETacFont::Display, 18.f, TacStyle::Text, ETextJustify::Center);
	SpectatorHint = MakeText(FText::GetEmpty(), ETacFont::Body, 10.f, TacStyle::TextDim, ETextJustify::Center);
	UVerticalBox* Watching = Make<UVerticalBox>();
	Add(Watching, MakeText(LOCTEXT("Watching", "WATCHING"), ETacFont::Label, 8.f, TacStyle::TextDim), FMargin(), HAlign_Center);
	Add(Watching, SpectatorName, FMargin(), HAlign_Center);
	Add(Watching, SpectatorHint, FMargin(0.f, 2.f, 0.f, 0.f), HAlign_Center);
	SpectatorRow = MakePlate(Watching, TacStyle::Plate, FMargin(26.f, 7.f));

	Performance = MakeText(FText::GetEmpty(), ETacFont::Mono, 9.f, TacStyle::TextDim, ETextJustify::Right);

	constexpr double Margin = TacStyle::ScreenMargin;
	Panels = Make<UCanvasPanel>();
	Stretch(Panels, Centre);
	Place(Panels, Strip, FVector2D(0.5, 0.0), FVector2D(0.5, 0.0), FVector2D(0.0, 20.0));
	Place(Panels, KillFeed, FVector2D(0.0, 0.0), FVector2D(0.0, 0.0), FVector2D(Margin, 24.0));
	Place(Panels, Crew, FVector2D(0.0, 0.5), FVector2D(0.0, 0.5), FVector2D(Margin, -40.0));
	Place(Panels, Vitals, FVector2D(0.0, 1.0), FVector2D(0.0, 1.0), FVector2D(Margin, -Margin));
	Place(Panels, Rail, FVector2D(1.0, 1.0), FVector2D(1.0, 1.0), FVector2D(-Margin, -Margin));
	Place(Panels, SpectatorRow, FVector2D(0.5, 1.0), FVector2D(0.5, 1.0), FVector2D(0.0, -Margin));
	Place(Panels, Performance, FVector2D(1.0, 0.0), FVector2D(1.0, 0.0), FVector2D(-12.0, 8.0));

	// Sight-blocking effects are painted by the reticle: above the markers, below the instruments.
	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Stretch(Canvas, Markers);
	Stretch(Canvas, Reticle);
	Stretch(Canvas, Panels);
	return Canvas;
}

void UTacHudOverlay::SetReduced(bool bReduced)
{
	SetShown(*Panels, !bReduced);
	Markers->SetRenderOpacity(bReduced ? 0.f : 1.f);
}

FTacHudContext UTacHudOverlay::GatherContext() const
{
	FTacHudContext Context;
	Context.Controller = GetMatchController();
	Context.Match = GetMatchState();
	Context.Self = GetMatchPlayer();
	if (!Context.Controller)
	{
		return Context;
	}
	Context.Viewed = Context.Controller->GetViewedCharacter();
	Context.bSpectating = Context.Controller->IsSpectatingOther();
	Context.bMenuOpen = Context.Controller->IsMenuOpen();
	const ATacCharacter* Own = Context.Controller->GetTacCharacter();
	Context.bAlive = Own && Own->IsAlive();
	Context.Team = Context.Self ? Context.Self->GetTeam() : ETacTeam::None;
	Context.Side = Context.Match ? Context.Match->GetSideOf(Context.Team) : ETacSide::None;
	if (Context.Viewed)
	{
		Context.ViewedInfo = Context.Controller->GetTeamView()->Find(Context.Viewed->GetPlayerState<ATacPlayerState>());
	}
	return Context;
}

void UTacHudOverlay::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const FTacHudContext Context = GatherContext();
	for (UTacHudElement* Element : Elements)
	{
		Element->Refresh(Context, InDeltaTime);
	}
	RefreshSpectator(Context);
	RefreshPerformance(InDeltaTime);
}

void UTacHudOverlay::RefreshSpectator(const FTacHudContext& Context)
{
	const bool bShow = Context.bSpectating && Context.Viewed && Context.Viewed->GetPlayerState();
	SetShown(*SpectatorRow, bShow);
	if (!bShow)
	{
		return;
	}
	const FString Name = Context.Viewed->GetPlayerState()->GetPlayerName();
	if (ShownSpectated.Update(Name))
	{
		SpectatorName->SetText(FText::FromString(Name));
		SpectatorHint->SetText(FText::Format(LOCTEXT("SpectateHint", "[{0}] next   [{1}] previous"), TacStyle::GetKeyName(TEXT("Fire")), TacStyle::GetKeyName(TEXT("AltFire"))));
	}
}

void UTacHudOverlay::RefreshPerformance(float DeltaSeconds)
{
	const bool bShow = UTacUserSettings::Get().bShowPerformance;
	SetShown(*Performance, bShow);
	if (!bShow)
	{
		return;
	}
	PerformanceTime += DeltaSeconds;
	++PerformanceFrames;
	if (PerformanceTime >= 0.5f)
	{
		const ATacPlayerState* Self = GetMatchPlayer();
		const int32 Ping = Self ? FMath::RoundToInt(Self->GetPingInMilliseconds()) : 0;
		const float Frame = PerformanceTime / PerformanceFrames;
		Performance->SetText(FText::FromString(FString::Printf(TEXT("%3.0f fps  %4.1f ms  ping %d"), 1.f / FMath::Max(Frame, UE_SMALL_NUMBER), Frame * 1000.f, Ping)));
		PerformanceTime = 0.f;
		PerformanceFrames = 0;
	}
}

#undef LOCTEXT_NAMESPACE
