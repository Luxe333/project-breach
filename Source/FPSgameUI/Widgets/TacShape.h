#pragma once

#include "Widgets/TacWidget.h"
#include "TacShape.generated.h"

/**
 * Painted background for cards and tiles: a plate with its top right corner cut off, an optional stripe along the
 * left edge and an optional glow rising from the bottom. Sized by the slot it sits in; never takes mouse input.
 */
UCLASS()
class FPSGAMEUI_API UTacShape : public UTacWidget
{
	GENERATED_BODY()

public:
	void SetFill(const FLinearColor& InFill) { Fill = InFill; }
	void SetEdge(const FLinearColor& InEdge, float InWidth = 4.f) { Edge = InEdge; EdgeWidth = InWidth; }
	void SetGlow(const FLinearColor& InGlow) { Glow = InGlow; }
	void SetOutline(const FLinearColor& InOutline) { Outline = InOutline; }
	void SetCut(float InCut) { Cut = InCut; }

protected:
	virtual UWidget* Build() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FLinearColor Fill = TacStyle::PlateRaised;
	FLinearColor Edge = FLinearColor::Transparent;
	FLinearColor Glow = FLinearColor::Transparent;
	FLinearColor Outline = FLinearColor::Transparent;
	float EdgeWidth = 4.f;
	float Cut = 14.f;
};
