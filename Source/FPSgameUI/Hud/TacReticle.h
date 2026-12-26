#pragma once

#include "Hud/TacHudElement.h"
#include "TacReticle.generated.h"

class FTacPainter;
struct FTacCrosshairSettings;

/**
 * Everything painted over the world around the point of aim: crosshair, optic, hit confirmation, damage direction and
 * the effects that take sight away (flash, smoke). Drawn directly every frame; nothing here is laid out.
 */
UCLASS()
class FPSGAMEUI_API UTacReticle : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

	void ShowHit(ETacHitRegion Region, bool bKilled);
	void ShowDamage(const FVector& Origin, float Amount);

	/** Shared with the preview on the settings screen. GapPixels is the opening added by the weapon's inaccuracy. */
	static void PaintCrosshair(const FTacPainter& Painter, const FVector2f& Center, const FTacCrosshairSettings& Style, float GapPixels);

	/** Radius on screen of a cone with the given half-angle, in units of the screen width. */
	static float ConeToScreen(float HalfAngleDegrees, float HorizontalFov);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	void PaintOptic(FTacPainter& Painter, const FVector2f& Size) const;
	void PaintHit(const FTacPainter& Painter, const FVector2f& Center) const;
	void PaintDamage(const FTacPainter& Painter, const FVector2f& Center) const;

	struct FDamageMark
	{
		FVector Origin = FVector::ZeroVector;
		float Strength = 0.f;
		double Time = 0.0;
	};

	TArray<FDamageMark> DamageMarks;

	double HitTime = -10.0;
	ETacHitRegion HitRegion = ETacHitRegion::None;
	bool bHitKilled = false;

	//~ Sampled in Refresh, read while painting
	double Now = 0.0;
	FVector ViewLocation = FVector::ZeroVector;
	float ViewYaw = 0.f;
	float SpreadRadius = 0.f;
	float Blindness = 0.f;
	float SmokeAlpha = 0.f;
	bool bShowCrosshair = false;
	bool bOptic = false;
};
