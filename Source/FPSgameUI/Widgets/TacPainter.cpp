#include "Widgets/TacPainter.h"

#include "Engine/Texture2D.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Style/TacStyle.h"
#include "Styling/WidgetStyle.h"

FTacPainter::FTacPainter(const FGeometry& InGeometry, FSlateWindowElementList& InElements, int32 InLayer, const FWidgetStyle& Style)
	: Geometry(InGeometry)
	, Elements(InElements)
	, Tint(Style.GetColorAndOpacityTint())
	, Layer(InLayer)
	, Pixel(1.f / FMath::Max(InGeometry.Scale, 0.01f))
{
}

FVector2f FTacPainter::Snap(const FVector2f& Position) const
{
	// Rounded in screen space: the widget itself may start at a fractional pixel.
	const FVector2f Absolute = Geometry.LocalToAbsolute(Position);
	return Geometry.AbsoluteToLocal(FVector2f(FMath::RoundToFloat(Absolute.X), FMath::RoundToFloat(Absolute.Y)));
}

void FTacPainter::Box(const FVector2f& Position, const FVector2f& Size, const FLinearColor& Color) const
{
	FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)), TacStyle::GetFill(), ESlateDrawEffect::None, Tinted(Color));
}

void FTacPainter::Frame(const FVector2f& Position, const FVector2f& Size, const FLinearColor& Color, float Thickness) const
{
	Box(Position, FVector2f(Size.X, Thickness), Color);
	Box(Position + FVector2f(0.f, Size.Y - Thickness), FVector2f(Size.X, Thickness), Color);
	Box(Position, FVector2f(Thickness, Size.Y), Color);
	Box(Position + FVector2f(Size.X - Thickness, 0.f), FVector2f(Thickness, Size.Y), Color);
}

void FTacPainter::Line(const FVector2f& From, const FVector2f& To, const FLinearColor& Color, float Thickness) const
{
	FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), TArray<FVector2f>{ From, To }, ESlateDrawEffect::None, Tinted(Color), true, Thickness);
}

void FTacPainter::Arc(const FVector2f& Center, float Radius, float StartDegrees, float SweepDegrees, const FLinearColor& Color, float Thickness) const
{
	const int32 Steps = FMath::Max(2, FMath::CeilToInt(FMath::Abs(SweepDegrees) / 6.f));
	TArray<FVector2f> Points;
	Points.Reserve(Steps + 1);
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Angle = FMath::DegreesToRadians(StartDegrees + SweepDegrees * Step / Steps);
		Points.Add(Center + FVector2f(FMath::Cos(Angle), FMath::Sin(Angle)) * Radius);
	}
	FSlateDrawElement::MakeLines(Elements, Layer, Geometry.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Tinted(Color), true, Thickness);
}

void FTacPainter::Picture(const UTexture2D* Texture, const FVector2f& Center, const FVector2f& Size, const FLinearColor& Color) const
{
	if (!Texture)
	{
		return;
	}
	FSlateBrush Brush;
	Brush.SetResourceObject(const_cast<UTexture2D*>(Texture));
	Brush.ImageSize = Size;
	FSlateDrawElement::MakeBox(Elements, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Center - Size * 0.5f)), &Brush, ESlateDrawEffect::None, Tinted(Color));
}

void FTacPainter::Fill(TConstArrayView<FVector2f> Points, TConstArrayView<SlateIndex> Triangles, TConstArrayView<FLinearColor> Colors) const
{
	// Custom geometry needs a brush with a real texture behind it. The plain fill brush has none.
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
	if (!Handle.IsValid() || Points.Num() < 3 || Triangles.Num() < 3)
	{
		return;
	}
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	TArray<FSlateVertex> Vertices;
	Vertices.Reserve(Points.Num());
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const FLinearColor& Color = Colors[FMath::Min(Index, Colors.Num() - 1)];
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Points[Index], FVector2f(0.5f, 0.5f), Tinted(Color).ToFColor(true)));
	}
	TArray<SlateIndex> Indices(Triangles.GetData(), Triangles.Num());
	FSlateDrawElement::MakeCustomVerts(Elements, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
}

void FTacPainter::Polygon(TConstArrayView<FVector2f> Points, const FLinearColor& Color) const
{
	Polygon(Points, TConstArrayView<FLinearColor>(&Color, 1));
}

void FTacPainter::Polygon(TConstArrayView<FVector2f> Points, TConstArrayView<FLinearColor> Colors) const
{
	TArray<SlateIndex, TInlineAllocator<48>> Triangles;
	for (int32 Index = 1; Index + 1 < Points.Num(); ++Index)
	{
		Triangles.Append({ 0, static_cast<SlateIndex>(Index), static_cast<SlateIndex>(Index + 1) });
	}
	Fill(Points, Triangles, Colors);
}

void FTacPainter::Sector(const FVector2f& Center, float Inner, float Outer, float StartDegrees, float SweepDegrees, const FLinearColor& Color) const
{
	const int32 Steps = FMath::Max(2, FMath::CeilToInt(FMath::Abs(SweepDegrees) / 4.f));
	TArray<FVector2f, TInlineAllocator<200>> Points;
	TArray<SlateIndex, TInlineAllocator<600>> Triangles;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Angle = FMath::DegreesToRadians(StartDegrees + SweepDegrees * Step / Steps);
		const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		Points.Add(Center + Direction * Inner);
		Points.Add(Center + Direction * Outer);
		if (Step < Steps)
		{
			const SlateIndex Base = static_cast<SlateIndex>(Step * 2);
			Triangles.Append({ Base, static_cast<SlateIndex>(Base + 1), static_cast<SlateIndex>(Base + 2), static_cast<SlateIndex>(Base + 2), static_cast<SlateIndex>(Base + 1), static_cast<SlateIndex>(Base + 3) });
		}
	}
	Fill(Points, Triangles, TConstArrayView<FLinearColor>(&Color, 1));
}

void FTacPainter::CutPlate(const FVector2f& Position, const FVector2f& Size, float Cut, const FLinearColor& Color) const
{
	const float C = FMath::Clamp(Cut, 0.f, FMath::Min(Size.X, Size.Y));
	const FVector2f Points[] = { Position, Position + FVector2f(Size.X - C, 0.f), Position + FVector2f(Size.X, C), Position + Size, Position + FVector2f(0.f, Size.Y) };
	Polygon(Points, Color);
}

void FTacPainter::Aperture(const FVector2f& Center, float Radius, const FLinearColor& Color) const
{
	// Custom geometry needs a brush with a real texture behind it. The plain fill brush has none.
	const FSlateResourceHandle Handle = FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush("GenericWhiteBox"));
	if (!Handle.IsValid())
	{
		return;
	}
	constexpr int32 Segments = 96;
	const float Outer = static_cast<float>(Geometry.GetLocalSize().Size()) + Radius;
	const FSlateRenderTransform& Transform = Geometry.GetAccumulatedRenderTransform();
	const FColor Vertex = Tinted(Color).ToFColor(true);

	TArray<FSlateVertex> Vertices;
	TArray<SlateIndex> Indices;
	Vertices.Reserve((Segments + 1) * 2);
	Indices.Reserve(Segments * 6);
	for (int32 Index = 0; Index <= Segments; ++Index)
	{
		const float Angle = UE_TWO_PI * Index / Segments;
		const FVector2f Direction(FMath::Cos(Angle), FMath::Sin(Angle));
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + Direction * Radius, FVector2f(0.5f, 0.5f), Vertex));
		Vertices.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(Transform, Center + Direction * Outer, FVector2f(0.5f, 0.5f), Vertex));
		if (Index < Segments)
		{
			const SlateIndex Base = static_cast<SlateIndex>(Index * 2);
			Indices.Append({ Base, static_cast<SlateIndex>(Base + 1), static_cast<SlateIndex>(Base + 2), static_cast<SlateIndex>(Base + 2), static_cast<SlateIndex>(Base + 1), static_cast<SlateIndex>(Base + 3) });
		}
	}
	FSlateDrawElement::MakeCustomVerts(Elements, Layer, Handle, Vertices, Indices, nullptr, 0, 0);
}

void FTacPainter::Text(const FText& String, const FVector2f& Position, const FSlateFontInfo& Font, const FLinearColor& Color, const FVector2f& Pivot) const
{
	const FVector2f Size = FVector2f(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(String, Font));
	const FVector2f Corner = Position - Size * Pivot;
	FSlateDrawElement::MakeText(Elements, Layer, Geometry.ToPaintGeometry(Size, FSlateLayoutTransform(Corner)), String, Font, ESlateDrawEffect::None, Tinted(Color));
}
