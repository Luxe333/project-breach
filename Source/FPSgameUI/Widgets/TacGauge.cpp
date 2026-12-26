#include "Widgets/TacGauge.h"

#include "Widgets/TacPainter.h"

UWidget* UTacGauge::Build()
{
	Frame = MakeSized(MakeSpace(1.f, 1.f), 100.f, 6.f);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	return Frame;
}

void UTacGauge::Setup(float InWidth, float InHeight, int32 InSegments, bool bInTail)
{
	Frame->SetWidthOverride(InWidth);
	Frame->SetHeightOverride(InHeight);
	Segments = FMath::Max(1, InSegments);
	bTail = bInTail;
}

void UTacGauge::SetFraction(float InFraction)
{
	const float New = FMath::Clamp(InFraction, 0.f, 1.f);
	if (New < Fraction && bTail)
	{
		TailDelay = 0.35f;
	}
	Fraction = New;
	Tail = FMath::Max(Tail, Fraction);
}

void UTacGauge::SetColor(const FLinearColor& InColor)
{
	Color = InColor;
}

void UTacGauge::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	TailDelay = FMath::Max(0.f, TailDelay - InDeltaTime);
	if (TailDelay <= 0.f)
	{
		Tail = bTail ? FMath::FInterpTo(Tail, Fraction, InDeltaTime, 9.f) : Fraction;
	}
}

int32 UTacGauge::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	if (bCentred)
	{
		const float Width = Size.X * Fraction;
		Painter.Box(FVector2f::ZeroVector, Size, TacStyle::WithAlpha(TacStyle::Rule, 0.55f));
		Painter.Raise();
		Painter.Box(FVector2f((Size.X - Width) * 0.5f, 0.f), FVector2f(Width, Size.Y), Color);
		return Painter.GetLayer();
	}

	const float Space = Segments > 1 ? 2.f : 0.f;
	const float Width = (Size.X - Space * (Segments - 1)) / Segments;
	for (int32 Index = 0; Index < Segments; ++Index)
	{
		const FVector2f Corner(Index * (Width + Space), 0.f);
		const auto Share = [this, Index](float Value) { return FMath::Clamp(Value * Segments - Index, 0.f, 1.f); };
		Painter.Box(Corner, FVector2f(Width, Size.Y), TacStyle::WithAlpha(TacStyle::Rule, 0.55f));
		if (const float Lost = Share(Tail); bTail && Lost > Share(Fraction))
		{
			Painter.Box(Corner, FVector2f(Width * Lost, Size.Y), TacStyle::WithAlpha(TacStyle::Danger, 0.75f));
		}
		if (const float Held = Share(Fraction); Held > 0.f)
		{
			Painter.Box(Corner, FVector2f(Width * Held, Size.Y), Color);
		}
	}
	return Painter.GetLayer();
}
