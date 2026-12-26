#pragma once

#include "Widgets/TacWidget.h"
#include "TacSettingsScreen.generated.h"

class UScrollBox;
class UTacButton;
class UTacUserSettings;

/** Live picture of the crosshair on a light and a dark background. */
UCLASS()
class FPSGAMEUI_API UTacCrosshairPreview : public UTacWidget
{
	GENERATED_BODY()

protected:
	virtual UWidget* Build() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/**
 * All options, used by the main menu and during a match. Changes act immediately so they can be judged; only the
 * resolution waits for the Apply button. Everything is written to GameUserSettings.ini when the screen closes.
 */
UCLASS()
class FPSGAMEUI_API UTacSettingsScreen : public UTacWidget
{
	GENERATED_BODY()

public:
	TFunction<void()> OnClosed;

	void Open();
	/** Applies and saves. */
	void Commit();

protected:
	virtual UWidget* Build() override;

private:
	enum class EPage : uint8
	{
		Video,
		Graphics,
		Audio,
		Mouse,
		Keys,
		Crosshair,
		Count
	};

	void ShowPage(EPage Page);
	void BuildVideo(UTacUserSettings& Settings);
	void BuildGraphics(UTacUserSettings& Settings);
	void BuildAudio(UTacUserSettings& Settings);
	void BuildMouse(UTacUserSettings& Settings);
	void BuildKeys(UTacUserSettings& Settings);
	void BuildCrosshair(UTacUserSettings& Settings);
	void SetKey(FName Binding, const FKey& Key);
	void RestoreDefaults();

	/** Volumes and key bindings act on running systems and have to be pushed there. */
	void ApplyLive();

	//~ Rows
	void AddHeading(const FText& Text);
	void AddRow(const FText& Label, UWidget* Control, const FText& Hint = FText::GetEmpty());
	void AddSlider(const FText& Label, float Min, float Max, float Step, float Value, int32 Digits, TFunction<void(float)> Changed, const FText& Hint = FText::GetEmpty());
	void AddChoice(const FText& Label, const TArray<FText>& Options, int32 Index, TFunction<void(int32)> Changed, const FText& Hint = FText::GetEmpty());
	void AddToggle(const FText& Label, bool bValue, TFunction<void(bool)> Changed, const FText& Hint = FText::GetEmpty());

	UPROPERTY(Transient)
	TObjectPtr<UScrollBox> Rows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTacButton>> PageButtons;

	UPROPERTY(Transient)
	TObjectPtr<UTacButton> ApplyButton;

	EPage Current = EPage::Video;
};
