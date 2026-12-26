#pragma once

#include "Hud/TacHudElement.h"
#include "TacHudOverlay.generated.h"

class UTacCentrePanel;
class UTacCrewList;
class UTacKillFeed;
class UTacLoadoutRail;
class UTacMarkers;
class UTacMatchStrip;
class UTacReticle;
class UTacVitalsPanel;

/**
 * The in-game HUD. Arranges the elements, gathers the shared context once per frame and hands it to each of them.
 * Runs on Slate's tick, after the world: cameras and projected markers are always from the frame that is drawn.
 */
UCLASS()
class FPSGAMEUI_API UTacHudOverlay : public UTacWidget
{
	GENERATED_BODY()

public:
	UTacReticle* GetReticle() const { return Reticle; }
	UTacKillFeed* GetKillFeed() const { return KillFeed; }
	UTacCentrePanel* GetCentre() const { return Centre; }

	/** Keeps only what is painted over the world, e.g. while a full-screen menu is open. */
	void SetReduced(bool bReduced);

protected:
	virtual UWidget* Build() override;
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	FTacHudContext GatherContext() const;
	void RefreshSpectator(const FTacHudContext& Context);
	void RefreshPerformance(float DeltaSeconds);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacHudElement>> Elements;

	UPROPERTY(Transient)
	TObjectPtr<UTacMarkers> Markers;

	UPROPERTY(Transient)
	TObjectPtr<UTacReticle> Reticle;

	UPROPERTY(Transient)
	TObjectPtr<UTacMatchStrip> Strip;

	UPROPERTY(Transient)
	TObjectPtr<UTacVitalsPanel> Vitals;

	UPROPERTY(Transient)
	TObjectPtr<UTacLoadoutRail> Rail;

	UPROPERTY(Transient)
	TObjectPtr<UTacCrewList> Crew;

	UPROPERTY(Transient)
	TObjectPtr<UTacKillFeed> KillFeed;

	UPROPERTY(Transient)
	TObjectPtr<UTacCentrePanel> Centre;

	/** Everything except reticle and markers. */
	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> Panels;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> SpectatorRow;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpectatorName;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpectatorHint;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Performance;

	TTacShown<FString> ShownSpectated;
	float PerformanceTime = 0.f;
	int32 PerformanceFrames = 0;
};
