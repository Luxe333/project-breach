#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"

class FSlateWindowElementList;
class FWidgetStyle;
class UTexture2D;

/**
 * Immediate-mode drawing for widgets that change every frame (reticle, gauges, markers). Works in the local units of
 * one widget and applies its inherited opacity.
 */
class FTacPainter
{
public:
	FTacPainter(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& Style);

	void Box(const FVector2f& Position, const FVector2f& Size, const FLinearColor& Color) const;
	void Frame(const FVector2f& Position, const FVector2f& Size, const FLinearColor& Color, float Thickness = 1.f) const;
	void Line(const FVector2f& From, const FVector2f& To, const FLinearColor& Color, float Thickness = 1.f) const;
	void Arc(const FVector2f& Center, float Radius, float StartDegrees, float SweepDegrees, const FLinearColor& Color, float Thickness) const;
	void Picture(const UTexture2D* Texture, const FVector2f& Center, const FVector2f& Size, const FLinearColor& Color) const;

	/** Filled convex polygon, corners in order. */
	void Polygon(TConstArrayView<FVector2f> Points, const FLinearColor& Color) const;
	/** The same with one colour per corner, blended across the surface. */
	void Polygon(TConstArrayView<FVector2f> Points, TConstArrayView<FLinearColor> Colors) const;

	/** Filled piece of a ring. Degrees, clockwise from the right, as on screen. */
	void Sector(const FVector2f& Center, float Inner, float Outer, float StartDegrees, float SweepDegrees, const FLinearColor& Color) const;

	/** Rectangle with its top right corner cut off: the outline of cards and tiles. */
	void CutPlate(const FVector2f& Position, const FVector2f& Size, float Cut, const FLinearColor& Color) const;

	/** Filled area between a circle and the edges of the widget. */
	void Aperture(const FVector2f& Center, float Radius, const FLinearColor& Color) const;

	/** Pivot: 0 = left/top, 0.5 = centred, 1 = right/bottom of the position. */
	void Text(const FText& String, const FVector2f& Position, const FSlateFontInfo& Font, const FLinearColor& Color, const FVector2f& Pivot = FVector2f::ZeroVector) const;

	/** Local length of one physical pixel, to place hairlines exactly. */
	float GetPixel() const { return Pixel; }
	FVector2f Snap(const FVector2f& Position) const;

	/** Subsequent calls draw on top of previous ones. */
	void Raise() { ++Layer; }
	int32 GetLayer() const { return Layer; }

private:
	void Fill(TConstArrayView<FVector2f> Points, TConstArrayView<SlateIndex> Triangles, TConstArrayView<FLinearColor> Colors) const;
	FLinearColor Tinted(const FLinearColor& Color) const { return Color * Tint; }

	const FGeometry& Geometry;
	FSlateWindowElementList& Elements;
	FLinearColor Tint;
	int32 Layer;
	float Pixel;
};
