#pragma once

#include "Widgets/TacWidget.h"
#include "TacGauge.generated.h"

/** Segmented bar for anything between empty and full. Losses linger for a moment as a paler tail. */
UCLASS()
class FPSGAMEUI_API UTacGauge : public UTacWidget
{
	GENERATED_BODY()

public:
	/** Segments = 1 draws one continuous bar. Mirrored fills from the right, centred from the middle outwards. */
	void Setup(float InWidth, float InHeight, int32 InSegments, bool bInTail = false);
	void SetCentred(bool bInCentred) { bCentred = bInCentred; }

	void SetFraction(float InFraction);
	void SetColor(const FLinearColor& InColor);

protected:
	virtual UWidget* Build() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USizeBox> Frame;

	FLinearColor Color = TacStyle::Accent;
	float Fraction = 0.f;
	float Tail = 0.f;
	float TailDelay = 0.f;
	int32 Segments = 1;
	bool bTail = false;
	bool bCentred = false;
};
