#pragma once

#include "Hud/TacHudElement.h"
#include "TacMarkers.generated.h"

class ATacBreachCore;
class ATacObjectiveSite;

/**
 * Labels pinned to places in the world: facilities, the Core and team-mates. Everything shown here is information the
 * viewing side is entitled to; the position of a dropped Core, for example, is only drawn for attackers.
 */
UCLASS()
class FPSGAMEUI_API UTacMarkers : public UTacHudElement
{
	GENERATED_BODY()

public:
	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	struct FMarker
	{
		FVector2f Position = FVector2f::ZeroVector;
		FText Letter;
		FText Caption;
		ETacGlyph Glyph = ETacGlyph::None;
		FLinearColor Color = FLinearColor::White;
		float Scale = 1.f;
		/** Pinned to the edge because the place is out of view. */
		bool bOffScreen = false;
		bool bChevron = false;
	};

	/** Returns false if the place is behind the camera and bClamp is off. */
	bool Project(const FTacHudContext& Context, const FVector& Location, bool bClamp, FMarker& OutMarker) const;
	void AddObjectives(const FTacHudContext& Context);
	void AddTeam(const FTacHudContext& Context);

	TArray<FMarker> Markers;
	TArray<TWeakObjectPtr<ATacObjectiveSite>> Sites;
	FVector2f Extent = FVector2f::ZeroVector;
};
