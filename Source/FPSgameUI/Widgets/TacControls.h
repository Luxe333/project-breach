#pragma once

#include "InputCoreTypes.h"
#include "Widgets/TacWidget.h"
#include "TacControls.generated.h"

/** Base of everything clickable: hover and press state, left and right click, interface sounds. */
UCLASS(Abstract)
class FPSGAMEUI_API UTacPressable : public UTacWidget
{
	GENERATED_BODY()

public:
	/** Called on release over the widget, like any button. */
	TFunction<void()> OnPressed;
	TFunction<void()> OnAlternatePressed;
	TFunction<void(bool /*bHovered*/)> OnHoverChanged;

	/** Greyed out and silent, but still reports hovering so that a reason can be shown. */
	void SetInteractive(bool bInInteractive);
	bool IsInteractive() const { return bInteractive; }

	void SetSelected(bool bInSelected);
	bool IsSelected() const { return bSelected; }

protected:
	/** Adapts the look to the current state. */
	virtual void UpdateLook() {}
	bool IsHot() const { return bHot; }

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;

private:
	bool bInteractive = true;
	bool bSelected = false;
	bool bHot = false;
};

/** Text button: label, optional note on the right, accent bar on the left while hovered or selected. */
UCLASS()
class FPSGAMEUI_API UTacButton : public UTacPressable
{
	GENERATED_BODY()

public:
	void SetLabel(const FText& Text);
	void SetNote(const FText& Text);
	void SetFontSize(float Size);
	/** Shows a centred symbol instead of text. Angle in degrees, clockwise. */
	void SetSymbol(ETacGlyph Glyph, float Size, float Angle = 0.f);
	/** Filled with the accent colour. One per screen at most. */
	void SetPrimary(bool bInPrimary);

protected:
	virtual UWidget* Build() override;
	virtual void UpdateLook() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBorder> Plate;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Bar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Note;

	UPROPERTY(Transient)
	TObjectPtr<UImage> Symbol;

	bool bPrimary = false;
};

/** Horizontal value bar. Drag, click or use the wheel. */
UCLASS()
class FPSGAMEUI_API UTacSlider : public UTacWidget
{
	GENERATED_BODY()

public:
	TFunction<void(float)> OnChanged;

	void Setup(float InMin, float InMax, float InStep);
	void SetValue(float InValue);
	float GetValue() const { return Value; }

protected:
	virtual UWidget* Build() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	void SetFromPointer(const FGeometry& Geometry, const FPointerEvent& Event);
	void Commit(float NewValue);

	float Min = 0.f;
	float Max = 1.f;
	float Step = 0.f;
	float Value = 0.f;
	bool bDragging = false;
};

/** Button that waits for the next key or mouse button. Escape cancels, Delete clears the binding. */
UCLASS()
class FPSGAMEUI_API UTacKeyCapture : public UTacPressable
{
	GENERATED_BODY()

public:
	/** An invalid key means: deliberately unbound. */
	TFunction<void(const FKey&)> OnCaptured;

	void SetKey(const FKey& Key);

protected:
	virtual UWidget* Build() override;
	virtual void UpdateLook() override;
	virtual void NativeOnInitialized() override;
	virtual bool NativeSupportsKeyboardFocus() const override { return true; }
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnFocusLost(const FFocusEvent& InFocusEvent) override;

private:
	void Listen();
	void Finish(const FKey* Key);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> Plate;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	FKey Current;
	bool bListening = false;
};

/** Cycles through a list of options with arrows on both sides. */
UCLASS()
class FPSGAMEUI_API UTacChoice : public UTacWidget
{
	GENERATED_BODY()

public:
	TFunction<void(int32)> OnChanged;

	void SetOptions(const TArray<FText>& InOptions, int32 InIndex);
	void SetIndex(int32 InIndex);
	int32 GetIndex() const { return Index; }

protected:
	virtual UWidget* Build() override;

private:
	void Move(int32 Direction);
	void Show();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> Pips;

	TArray<FText> Options;
	int32 Index = 0;
};
