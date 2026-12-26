#include "Hud/TacMarkers.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "EngineUtils.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Objectives/TacBreachCore.h"
#include "Objectives/TacObjectiveSite.h"
#include "Player/TacPlayerController.h"
#include "Widgets/TacPainter.h"

#define LOCTEXT_NAMESPACE "TacMarkers"

namespace
{
	constexpr float EdgeMargin = 70.f;
}

bool UTacMarkers::Project(const FTacHudContext& Context, const FVector& Location, bool bClamp, FMarker& OutMarker) const
{
	const APlayerCameraManager* View = Context.Controller->PlayerCameraManager;
	if (!View)
	{
		return false;
	}
	const FVector Local = View->GetCameraRotation().UnrotateVector(Location - View->GetCameraLocation());
	FVector2D Screen;
	const bool bInFront = Local.X > 10.0 && UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(Context.Controller, Location, Screen, false);
	const FVector2f Center = Extent * 0.5f;
	OutMarker.Position = FVector2f(Screen);
	const bool bInside = bInFront && OutMarker.Position.X > EdgeMargin && OutMarker.Position.X < Extent.X - EdgeMargin
		&& OutMarker.Position.Y > EdgeMargin && OutMarker.Position.Y < Extent.Y - EdgeMargin;
	if (bInside)
	{
		return true;
	}
	if (!bClamp)
	{
		return bInFront;
	}

	// Out of view: slide along the edge in the direction the player would have to turn.
	FVector2f Direction(static_cast<float>(Local.Y), static_cast<float>(-Local.Z));
	if (Local.X < 0.0)
	{
		Direction.Y = FMath::Abs(Direction.Y) + static_cast<float>(-Local.X) * 0.4f;
	}
	Direction = Direction.IsNearlyZero() ? FVector2f(0.f, 1.f) : Direction.GetSafeNormal();
	const FVector2f Room = Center - FVector2f(EdgeMargin, EdgeMargin * 1.6f);
	const float Reach = FMath::Min(Room.X / FMath::Max(FMath::Abs(Direction.X), 0.001f), Room.Y / FMath::Max(FMath::Abs(Direction.Y), 0.001f));
	OutMarker.Position = Center + Direction * Reach;
	OutMarker.bOffScreen = true;
	return true;
}

void UTacMarkers::AddObjectives(const FTacHudContext& Context)
{
	const ETacMatchPhase Phase = Context.Match->GetPhase();
	const FTacCoreStatus& Core = Context.Match->GetCoreStatus();
	const bool bRound = Phase == ETacMatchPhase::Staging || Tac::IsRoundActive(Phase);
	if (!bRound || !Context.Viewed)
	{
		return;
	}
	if (Sites.Num() == 0)
	{
		for (TActorIterator<ATacObjectiveSite> It(GetWorld()); It; ++It)
		{
			Sites.Add(*It);
		}
	}

	const FVector Eye = Context.Viewed->GetActorLocation();
	const auto Distance = [&Eye](const FVector& Place) { return FText::Format(LOCTEXT("Metres", "{0} m"), FMath::RoundToInt(FVector::Dist(Eye, Place) / 100.0)); };
	const bool bCarrying = Context.Viewed->GetInventory()->FindInSlot(ETacEquipSlot::Device) != nullptr;

	for (const TWeakObjectPtr<ATacObjectiveSite>& Site : Sites)
	{
		if (!Site.IsValid())
		{
			continue;
		}
		const bool bSeatedHere = Phase == ETacMatchPhase::Breach && Core.SiteId == Site->GetSiteId();
		if (Phase == ETacMatchPhase::Breach && !bSeatedHere)
		{
			continue;	// The other facility has stopped mattering.
		}
		// Standing inside, the label would only be in the way. A seated Core stays marked until it is close.
		const bool bInside = Site->Contains(Eye);
		FMarker Marker;
		const FVector Place = Site->GetActorLocation() + FVector(0.0, 0.0, 130.0);
		if ((bInside && !bSeatedHere) || !Project(Context, Place, bSeatedHere || bCarrying, Marker))
		{
			continue;
		}
		const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * UE_TWO_PI * 1.2f);
		Marker.Letter = FText::FromName(Site->GetSiteId());
		Marker.Caption = Distance(Site->GetActorLocation());
		Marker.Color = bSeatedHere ? FMath::Lerp(TacStyle::Amber, TacStyle::Danger, Pulse) : TacStyle::WithAlpha(TacStyle::Text, bCarrying ? 0.95f : 0.55f);
		Marker.Scale = bSeatedHere || bCarrying ? 1.15f : 1.f;
		Markers.Add(Marker);
	}

	if (Context.Side == ETacSide::Attack && Core.State == ETacCoreState::Dropped)
	{
		for (TActorIterator<ATacBreachCore> It(GetWorld()); It; ++It)
		{
			FMarker Marker;
			if (It->GetState() == ETacCoreState::Dropped && Project(Context, It->GetActorLocation() + FVector(0.0, 0.0, 50.0), true, Marker))
			{
				Marker.Glyph = ETacGlyph::Core;
				Marker.Caption = Distance(It->GetActorLocation());
				Marker.Color = TacStyle::Amber;
				Markers.Add(Marker);
			}
		}
	}

	// Never underneath the crew list, where neither could be read.
	for (FMarker& Marker : Markers)
	{
		const bool bAtCrewList = FMath::Abs(Marker.Position.Y - Extent.Y * 0.46f) < 110.f;
		Marker.Position.X = bAtCrewList ? FMath::Max(Marker.Position.X, 300.f) : Marker.Position.X;
	}
}

void UTacMarkers::AddTeam(const FTacHudContext& Context)
{
	const APlayerCameraManager* View = Context.Controller->PlayerCameraManager;
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		const ATacCharacter* Character = *It;
		if (Character == Context.Viewed || !Character->IsAlive() || Character->GetTeam() != Context.Team || !Character->GetPlayerState())
		{
			continue;
		}
		FMarker Marker;
		const FVector Head = Character->GetShotOrigin() + FVector(0.0, 0.0, 34.0);
		if (!Project(Context, Head, false, Marker))
		{
			continue;
		}
		// Names appear when looking roughly at somebody, the mark itself is always there.
		const bool bLookedAt = View && ((Head - View->GetCameraLocation()).GetSafeNormal() | View->GetCameraRotation().Vector()) > 0.985;
		Marker.bChevron = true;
		Marker.Caption = bLookedAt ? FText::FromString(Character->GetPlayerState()->GetPlayerName()) : FText::GetEmpty();
		Marker.Color = TacStyle::WithAlpha(TacStyle::GetSideColor(Context.Side), 0.85f);
		Markers.Add(Marker);
	}
}

void UTacMarkers::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	Markers.Reset();
	Extent = FVector2f(GetCachedGeometry().GetLocalSize());
	if (!Context.Match || !Context.Controller || Extent.X < 1.f)
	{
		return;
	}
	AddObjectives(Context);
	if (Tac::IsPlayingTeam(Context.Team))
	{
		AddTeam(Context);
	}
}

int32 UTacMarkers::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FLinearColor Shade = TacStyle::WithAlpha(TacStyle::Plate, 0.85f);
	for (const FMarker& Marker : Markers)
	{
		const FVector2f At = Marker.Position;
		if (Marker.bChevron)
		{
			Painter.Picture(UTacInterface::Get().FindGlyph(ETacGlyph::Chevron), At, FVector2f(11.f, 11.f), Marker.Color);
			if (!Marker.Caption.IsEmpty())
			{
				Painter.Text(Marker.Caption, At - FVector2f(0.f, 9.f), TacStyle::GetFont(ETacFont::Strong, 10.f), Marker.Color, FVector2f(0.5f, 1.f));
			}
			continue;
		}
		const float Size = 30.f * Marker.Scale;
		Painter.Box(At - FVector2f(Size, Size) * 0.5f, FVector2f(Size, Size), TacStyle::WithAlpha(Shade, Marker.Color.A));
		Painter.Frame(At - FVector2f(Size, Size) * 0.5f, FVector2f(Size, Size), Marker.Color, 2.f);
		if (Marker.Glyph != ETacGlyph::None)
		{
			Painter.Picture(UTacInterface::Get().FindGlyph(Marker.Glyph), At, FVector2f(Size, Size) * 0.66f, Marker.Color);
		}
		else
		{
			Painter.Text(Marker.Letter, At, TacStyle::GetFont(ETacFont::Display, 15.f * Marker.Scale), Marker.Color, FVector2f(0.5f, 0.5f));
		}
		Painter.Text(Marker.Caption, At + FVector2f(0.f, Size * 0.5f + 3.f), TacStyle::GetFont(ETacFont::Strong, 9.f), Marker.Color, FVector2f(0.5f, 0.f));
	}
	return LayerId;
}

#undef LOCTEXT_NAMESPACE
