#include "Widgets/TacShape.h"

#include "Widgets/TacPainter.h"

UWidget* UTacShape::Build()
{
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return MakeSpace(1.f, 1.f);
}

int32 UTacShape::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float C = FMath::Min(Cut, FMath::Min(Size.X, Size.Y) * 0.5f);
	Painter.CutPlate(FVector2f::ZeroVector, Size, C, Fill);

	if (Glow.A > 0.f)
	{
		// Rises from the bottom edge and fades out two thirds of the way up.
		Painter.Raise();
		const FLinearColor Clear(Glow.R, Glow.G, Glow.B, 0.f);
		const FVector2f Points[] = { FVector2f(0.f, Size.Y * 0.3f), FVector2f(Size.X, Size.Y * 0.3f), Size, FVector2f(0.f, Size.Y) };
		const FLinearColor Colors[] = { Clear, Clear, Glow, Glow };
		Painter.Polygon(Points, Colors);
	}
	if (Edge.A > 0.f)
	{
		Painter.Raise();
		Painter.Box(FVector2f::ZeroVector, FVector2f(EdgeWidth, Size.Y), Edge);
	}
	if (Outline.A > 0.f)
	{
		Painter.Raise();
		const float P = Painter.GetPixel();
		const FVector2f Corners[] = { FVector2f(P, P), FVector2f(Size.X - C, P), FVector2f(Size.X - P, C), FVector2f(Size.X - P, Size.Y - P), FVector2f(P, Size.Y - P) };
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Corners); ++Index)
		{
			Painter.Line(Corners[Index], Corners[(Index + 1) % UE_ARRAY_COUNT(Corners)], Outline, 1.f);
		}
	}
	return Painter.GetLayer();
}
