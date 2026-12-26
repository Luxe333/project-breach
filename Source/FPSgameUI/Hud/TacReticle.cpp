#include "Hud/TacReticle.h"

#include "Camera/PlayerCameraManager.h"
#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Engine/World.h"
#include "Equipment/TacSmokeVolume.h"
#include "Match/TacGameState.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacUserSettings.h"
#include "Weapons/TacFirearm.h"
#include "Widgets/TacPainter.h"

namespace
{
	constexpr double HitDuration = 0.22;
	constexpr double KillDuration = 0.45;
	constexpr double DamageDuration = 1.4;

	/** Share of the screen height covered by the eyepiece. */
	constexpr float OpticRadius = 0.46f;
}

float UTacReticle::ConeToScreen(float HalfAngleDegrees, float HorizontalFov)
{
	const float HalfWidth = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(HorizontalFov, 5.f, 170.f) * 0.5f));
	return 0.5f * FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(HalfAngleDegrees, 0.f, 45.f))) / HalfWidth;
}

void UTacReticle::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	Now = GetWorld()->GetRealTimeSeconds();
	DamageMarks.RemoveAll([this](const FDamageMark& Mark) { return Now - Mark.Time > DamageDuration; });

	const APlayerCameraManager* View = Context.Controller ? Context.Controller->PlayerCameraManager : nullptr;
	if (View)
	{
		ViewLocation = View->GetCameraLocation();
		ViewYaw = static_cast<float>(View->GetCameraRotation().Yaw);
	}

	const ATacCharacter* Viewed = Context.Viewed;
	const bool bAliveView = Viewed && Viewed->IsAlive();
	const ATacWeapon* Weapon = bAliveView ? Viewed->GetInventory()->GetActiveWeapon() : nullptr;
	const ATacFirearm* Firearm = Cast<ATacFirearm>(Weapon);

	bOptic = Firearm && Firearm->HasFullScopeOverlay();
	bShowCrosshair = bAliveView && !bOptic && !Viewed->IsSprinting();
	const float Spread = Weapon && View ? ConeToScreen(Weapon->GetCurrentSpread(), View->GetFOVAngle()) : 0.f;
	// Opens instantly, closes softly: the player must never be told they are more accurate than they are.
	SpreadRadius = Spread > SpreadRadius ? Spread : FMath::FInterpTo(SpreadRadius, Spread, DeltaSeconds, 22.f);

	Blindness = bAliveView ? Viewed->GetBlindness() : 0.f;
	const UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>();
	const bool bInSmoke = bAliveView && Smoke && Smoke->IsPointInSmoke(ViewLocation);
	SmokeAlpha = FMath::FInterpTo(SmokeAlpha, bInSmoke ? 1.f : 0.f, DeltaSeconds, bInSmoke ? 14.f : 7.f);
}

void UTacReticle::ShowHit(ETacHitRegion Region, bool bKilled)
{
	HitTime = GetWorld()->GetRealTimeSeconds();
	HitRegion = Region;
	bHitKilled = bKilled;
}

void UTacReticle::ShowDamage(const FVector& Origin, float Amount)
{
	const double Time = GetWorld()->GetRealTimeSeconds();
	// Hits from the same spot refresh one arc instead of stacking.
	FDamageMark* Same = DamageMarks.FindByPredicate([&Origin](const FDamageMark& Mark) { return FVector::DistSquared(Mark.Origin, Origin) < FMath::Square(300.0); });
	FDamageMark& Mark = Same ? *Same : DamageMarks.AddDefaulted_GetRef();
	Mark.Origin = Origin;
	Mark.Strength = FMath::Clamp(Mark.Strength + Amount / 45.f, 0.35f, 1.f);
	Mark.Time = Time;
}

// ---------------------------------------------------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------------------------------------------------

void UTacReticle::PaintCrosshair(const FTacPainter& Painter, const FVector2f& Center, const FTacCrosshairSettings& Style, float GapPixels)
{
	// Whole physical pixels only, otherwise the four arms end up with different widths.
	const float Pixel = Painter.GetPixel();
	const auto Whole = [](float Value) { return FMath::Max(1.f, FMath::RoundToFloat(Value)); };
	const float Thickness = Whole(Style.Thickness);
	const float Length = FMath::RoundToFloat(Style.Length);
	const float Gap = FMath::RoundToFloat(Style.Gap + GapPixels);
	const FVector2f Middle = Painter.Snap(Center);
	const float Half = FMath::FloorToFloat(Thickness * 0.5f);
	const FLinearColor Outline(0.f, 0.f, 0.f, 0.75f * Style.Color.A);

	const auto Draw = [&](float X, float Y, float Width, float Height)
	{
		if (Style.bOutline)
		{
			Painter.Box(Middle + FVector2f(X - 1.f, Y - 1.f) * Pixel, FVector2f(Width + 2.f, Height + 2.f) * Pixel, Outline);
		}
		Painter.Box(Middle + FVector2f(X, Y) * Pixel, FVector2f(Width, Height) * Pixel, Style.Color);
	};
	if (Length > 0.f)
	{
		Draw(-Gap - Length - Half, -Half, Length, Thickness);
		Draw(Gap + Thickness - Half, -Half, Length, Thickness);
		Draw(-Half, -Gap - Length - Half, Thickness, Length);
		Draw(-Half, Gap + Thickness - Half, Thickness, Length);
	}
	if (Style.bDot || Length <= 0.f)
	{
		Draw(-Half, -Half, Thickness, Thickness);
	}
}

void UTacReticle::PaintOptic(FTacPainter& Painter, const FVector2f& Size) const
{
	const FVector2f Center = Size * 0.5f;
	const float Radius = Size.Y * OpticRadius;
	Painter.Aperture(Center, Radius, FLinearColor(0.004f, 0.007f, 0.009f, 1.f));
	Painter.Raise();
	Painter.Arc(Center, Radius, 0.f, 360.f, FLinearColor(0.f, 0.f, 0.f, 1.f), 9.f);
	Painter.Arc(Center, Radius - 7.f, 0.f, 360.f, TacStyle::WithAlpha(TacStyle::Accent, 0.16f), 2.f);

	// Plumb-line reticle: the upper arm is missing, so the target's head is never covered. The gap shows the real cone.
	const FLinearColor Ink(0.f, 0.f, 0.f, 0.95f);
	const float Open = FMath::Max(7.f, SpreadRadius * Size.X);
	const float Thin = FMath::Max(1.25f, Painter.GetPixel());
	Painter.Line(Center + FVector2f(-Radius, 0.f), Center + FVector2f(-Open, 0.f), Ink, Thin);
	Painter.Line(Center + FVector2f(Open, 0.f), Center + FVector2f(Radius, 0.f), Ink, Thin);
	Painter.Line(Center + FVector2f(0.f, Open), Center + FVector2f(0.f, Radius), Ink, Thin);
	for (const float Side : { -1.f, 1.f })
	{
		Painter.Box(Center + FVector2f(Side > 0.f ? Radius * 0.52f : -Radius, -2.5f), FVector2f(Radius * 0.48f, 5.f), Ink);
		for (int32 Tick = 1; Tick <= 3; ++Tick)
		{
			Painter.Box(Center + FVector2f(Side * Radius * 0.12f * Tick - 0.75f, -5.f), FVector2f(1.5f, 10.f), Ink);
		}
	}
	Painter.Box(Center + FVector2f(-2.5f, Radius * 0.52f), FVector2f(5.f, Radius * 0.48f), Ink);
	for (int32 Tick = 1; Tick <= 3; ++Tick)
	{
		Painter.Box(Center + FVector2f(-8.f + Tick, Radius * 0.12f * Tick - 0.75f), FVector2f(16.f - Tick * 2.f, 1.5f), Ink);
	}
	Painter.Box(Center - FVector2f(1.25f, 1.25f), FVector2f(2.5f, 2.5f), TacStyle::Danger);
}

void UTacReticle::PaintHit(const FTacPainter& Painter, const FVector2f& Center) const
{
	const double Duration = bHitKilled ? KillDuration : HitDuration;
	const float Age = static_cast<float>((Now - HitTime) / Duration);
	if (Age < 0.f || Age >= 1.f)
	{
		return;
	}
	const bool bHead = HitRegion == ETacHitRegion::Head;
	const FLinearColor Color = bHitKilled ? TacStyle::Danger : (bHead ? TacStyle::Amber : FLinearColor::White);
	const float Alpha = 1.f - FMath::Square(Age);
	const float Start = 9.f + (bHitKilled ? 5.f : 2.f) * FMath::InterpEaseOut(0.f, 1.f, Age, 3.f);
	const float Length = bHitKilled ? 11.f : (bHead ? 9.f : 7.f);
	for (const FVector2f& Direction : { FVector2f(1.f, 1.f), FVector2f(-1.f, 1.f), FVector2f(1.f, -1.f), FVector2f(-1.f, -1.f) })
	{
		const FVector2f Unit = Direction * UE_INV_SQRT_2;
		Painter.Line(Center + Unit * Start, Center + Unit * (Start + Length), FLinearColor(0.f, 0.f, 0.f, 0.5f * Alpha), 4.f);
		Painter.Line(Center + Unit * Start, Center + Unit * (Start + Length), TacStyle::WithAlpha(Color, Alpha), 2.f);
	}
}

void UTacReticle::PaintDamage(const FTacPainter& Painter, const FVector2f& Center) const
{
	for (const FDamageMark& Mark : DamageMarks)
	{
		const FVector ToOrigin = Mark.Origin - ViewLocation;
		// Damage from right below or above (a fall, the Core underneath) has no useful bearing.
		if (ToOrigin.SizeSquared2D() < FMath::Square(60.0))
		{
			continue;
		}
		const float Bearing = FRotator::NormalizeAxis(static_cast<float>(ToOrigin.Rotation().Yaw) - ViewYaw);
		const float Alpha = Mark.Strength * (1.f - FMath::Square(static_cast<float>((Now - Mark.Time) / DamageDuration)));
		const float Sweep = 26.f + 22.f * Mark.Strength;
		Painter.Arc(Center, 168.f, Bearing - 90.f - Sweep * 0.5f, Sweep, TacStyle::WithAlpha(TacStyle::Danger, Alpha), 5.f);
		Painter.Arc(Center, 177.f, Bearing - 90.f - Sweep * 0.25f, Sweep * 0.5f, TacStyle::WithAlpha(TacStyle::Danger, Alpha * 0.6f), 3.f);
	}
}

int32 UTacReticle::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const FVector2f Center = Size * 0.5f;

	if (SmokeAlpha > 0.01f)
	{
		Painter.Box(FVector2f::ZeroVector, Size, FLinearColor(0.42f, 0.44f, 0.45f, 0.94f * SmokeAlpha));
		Painter.Raise();
	}
	if (bOptic)
	{
		PaintOptic(Painter, Size);
		Painter.Raise();
	}
	if (bShowCrosshair)
	{
		const FTacCrosshairSettings& Style = UTacUserSettings::Get().Crosshair;
		PaintCrosshair(Painter, Center, Style, Style.bDynamic ? SpreadRadius * Size.X / Painter.GetPixel() : 0.f);
		Painter.Raise();
	}
	PaintHit(Painter, Center);
	PaintDamage(Painter, Center);
	if (Blindness > 0.001f)
	{
		// White-out, then a slowly clearing veil.
		Painter.Raise();
		Painter.Box(FVector2f::ZeroVector, Size, FLinearColor(1.f, 1.f, 1.f, FMath::Min(1.f, Blindness * 1.6f)));
	}
	return Painter.GetLayer();
}
