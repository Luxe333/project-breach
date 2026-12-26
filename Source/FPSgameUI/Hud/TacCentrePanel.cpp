#include "Hud/TacCentrePanel.h"

#include "Character/TacCharacter.h"
#include "Character/TacInteraction.h"
#include "Character/TacInventoryComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Objectives/TacObjectiveSite.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacCentre"

namespace
{
	constexpr double BannerFade = 0.25;
	constexpr double PromptInterval = 0.1;
}

UWidget* UTacCentrePanel::Build()
{
	BannerTitle = MakeText(FText::GetEmpty(), ETacFont::Display, 34.f, TacStyle::Text, ETextJustify::Center);
	BannerDetail = MakeText(FText::GetEmpty(), ETacFont::Body, 13.f, TacStyle::Text, ETextJustify::Center);
	BannerRule = MakeRule(84.f, 2.f, TacStyle::Accent);
	UVerticalBox* Lines = Make<UVerticalBox>();
	Add(Lines, BannerTitle, FMargin(150.f, 10.f, 150.f, 2.f), HAlign_Center);
	Add(Lines, BannerRule, FMargin(0.f, 2.f, 0.f, 6.f), HAlign_Center);
	Add(Lines, BannerDetail, FMargin(150.f, 0.f, 150.f, 12.f), HAlign_Center);
	UImage* Backdrop = Make<UImage>();
	Backdrop->SetBrushFromTexture(UTacInterface::Get().Fade);
	Backdrop->SetColorAndOpacity(TacStyle::PlateSolid);
	UOverlay* Stack = Make<UOverlay>();
	Add(Stack, Backdrop);
	Add(Stack, Lines);
	Banner = Stack;

	PromptKey = MakeText(FText::GetEmpty(), ETacFont::Strong, 12.f, TacStyle::OnAccent, ETextJustify::Center);
	PromptText = MakeText(FText::GetEmpty(), ETacFont::Strong, 13.f);
	UHorizontalBox* Prompt = Make<UHorizontalBox>();
	Add(Prompt, MakePlate(PromptKey, TacStyle::Accent, FMargin(9.f, 3.f)));
	Add(Prompt, PromptText, FMargin(10.f, 0.f, 0.f, 0.f));
	PromptRow = MakePlate(Prompt, TacStyle::Plate, FMargin(6.f, 6.f, 14.f, 6.f));
	Progress = Make<UTacGauge>();
	Progress->Setup(280.f, 7.f, 1);
	UVerticalBox* Interaction = Make<UVerticalBox>();
	Add(Interaction, PromptRow, FMargin(0.f, 0.f, 0.f, 8.f), HAlign_Center);
	Add(Interaction, Progress, FMargin(), HAlign_Center);

	Directive = MakeText(FText::GetEmpty(), ETacFont::Label, 9.5f, TacStyle::Text, ETextJustify::Center);
	DirectiveRow = MakePlate(Directive, TacStyle::Plate, FMargin(14.f, 5.f));

	UCanvasPanel* Canvas = Make<UCanvasPanel>();
	Place(Canvas, Banner, FVector2D(0.5, 0.0), FVector2D(0.5, 0.0), FVector2D(0.0, 178.0));
	Place(Canvas, Interaction, FVector2D(0.5, 0.5), FVector2D(0.5, 0.0), FVector2D(0.0, 150.0));
	Place(Canvas, DirectiveRow, FVector2D(0.5, 0.0), FVector2D(0.5, 0.0), FVector2D(0.0, 108.0));
	return Canvas;
}

void UTacCentrePanel::Announce(const FText& Title, const FText& Detail, const FLinearColor& Color, float Seconds)
{
	BannerTitle->SetText(Title);
	BannerTitle->SetColorAndOpacity(FSlateColor(Color));
	BannerDetail->SetText(Detail);
	SetShown(*BannerDetail, !Detail.IsEmpty());
	BannerRule->SetColorAndOpacity(Color);
	BannerStart = GetWorld()->GetRealTimeSeconds();
	BannerEnd = BannerStart + Seconds;
}

void UTacCentrePanel::RefreshBanner()
{
	const double Now = GetWorld()->GetRealTimeSeconds();
	const bool bShow = Now < BannerEnd;
	SetShown(*Banner, bShow);
	if (bShow)
	{
		const float In = static_cast<float>(FMath::Clamp((Now - BannerStart) / BannerFade, 0.0, 1.0));
		const float Out = static_cast<float>(FMath::Clamp((BannerEnd - Now) / BannerFade, 0.0, 1.0));
		Banner->SetRenderOpacity(FMath::Min(In, Out));
		Banner->SetRenderTranslation(FVector2D(0.0, -10.0 * FMath::Square(1.0 - In)));
	}
}

void UTacCentrePanel::RefreshInteraction(const FTacHudContext& Context)
{
	const ATacCharacter* Viewed = Context.Viewed;
	const UTacInteractionComponent* Interaction = Viewed && Viewed->IsAlive() ? Viewed->GetInteraction() : nullptr;
	const bool bBusy = Interaction && Interaction->IsInteracting();
	SetShown(*Progress, bBusy);
	if (bBusy)
	{
		Progress->SetFraction(Interaction->GetProgress());
		Progress->SetColor(TacStyle::GetSideColor(Context.Side));
	}

	// Looking for something to use costs a scene query, ten times a second is plenty for a prompt.
	const double Now = GetWorld()->GetRealTimeSeconds();
	if (Now >= NextSearch)
	{
		NextSearch = Now + PromptInterval;
		const AActor* Target = Interaction && !Context.bSpectating && !Context.bMenuOpen ? (bBusy ? Interaction->GetInteractionTarget() : Interaction->FindTarget()) : nullptr;
		const ITacInteractable* Usable = Cast<ITacInteractable>(Target);
		bHasPrompt = Usable != nullptr;
		if (Usable)
		{
			const FText Prompt = Usable->GetInteractPrompt(*Viewed);
			if (ShownPrompt.Update(Prompt.ToString()))
			{
				PromptText->SetText(Prompt);
				PromptKey->SetText(TacStyle::GetKeyName(TEXT("Interact")));
			}
		}
	}
	SetShown(*PromptRow, bHasPrompt);
}

void UTacCentrePanel::RefreshDirective(const FTacHudContext& Context)
{
	// One line that always answers "what should I be doing".
	FText Text;
	if (Context.Match && Context.Viewed && Context.Viewed->IsAlive() && !Context.Match->IsPractice())
	{
		const ETacMatchPhase Phase = Context.Match->GetPhase();
		const bool bAttack = Context.Side == ETacSide::Attack;
		const FTacCoreStatus& Core = Context.Match->GetCoreStatus();
		const bool bCarrying = Context.Viewed->GetInventory()->FindInSlot(ETacEquipSlot::Device) != nullptr;
		if (Phase == ETacMatchPhase::Breach)
		{
			Text = bAttack ? LOCTEXT("Protect", "PROTECT THE CORE") : LOCTEXT("Purge", "PURGE THE CORE");
		}
		else if (Phase == ETacMatchPhase::Staging || Phase == ETacMatchPhase::Live)
		{
			if (!bAttack)
			{
				Text = LOCTEXT("Hold", "HOLD BOTH FACILITIES");
			}
			else if (Core.State == ETacCoreState::Dropped)
			{
				Text = LOCTEXT("Recover", "RECOVER THE CORE");
			}
			else
			{
				// The letters come from the map, so a map with other sites needs no new text.
				FString Letters;
				for (TActorIterator<ATacObjectiveSite> It(GetWorld()); It; ++It)
				{
					Letters += (Letters.IsEmpty() ? TEXT("") : TEXT(" OR ")) + It->GetSiteId().ToString();
				}
				Text = FText::Format(bCarrying ? LOCTEXT("Carry", "YOU CARRY THE CORE: SEAT IT AT {0}") : LOCTEXT("Escort", "ESCORT THE CORE TO {0}"), FText::FromString(Letters));
			}
		}
	}
	// Orientation at the start of a round, then only while the situation is special.
	const bool bShow = !Text.IsEmpty() && (Context.Match->GetPhase() != ETacMatchPhase::Live || Context.Match->GetPhaseTimeElapsed() < 6.f || Context.Match->GetCoreStatus().State == ETacCoreState::Dropped);
	SetShown(*DirectiveRow, bShow);
	if (bShow && ShownDirective.Update(Text.ToString()))
	{
		Directive->SetText(Text);
	}
}

void UTacCentrePanel::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	RefreshBanner();
	RefreshInteraction(Context);
	RefreshDirective(Context);
}

#undef LOCTEXT_NAMESPACE
