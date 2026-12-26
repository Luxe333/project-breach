#include "Widgets/TacControls.h"

#include "Widgets/TacPainter.h"

#define LOCTEXT_NAMESPACE "TacControls"

// ---------------------------------------------------------------------------------------------------------------------
// Pressable
// ---------------------------------------------------------------------------------------------------------------------

void UTacPressable::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetVisibility(ESlateVisibility::Visible);
	UpdateLook();
}

void UTacPressable::SetInteractive(bool bInInteractive)
{
	if (bInteractive != bInInteractive)
	{
		bInteractive = bInInteractive;
		UpdateLook();
	}
}

void UTacPressable::SetSelected(bool bInSelected)
{
	if (bSelected != bInSelected)
	{
		bSelected = bInSelected;
		UpdateLook();
	}
}

FReply UTacPressable::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FKey Button = InMouseEvent.GetEffectingButton();
	if (Button == EKeys::LeftMouseButton || (Button == EKeys::RightMouseButton && OnAlternatePressed))
	{
		// Captured, so that releasing elsewhere is noticed and cancels the click. The viewport keeps the keyboard.
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UTacPressable::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);	// Two fast clicks are two clicks.
}

FReply UTacPressable::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!HasMouseCapture())
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}
	if (InGeometry.IsUnderLocation(InMouseEvent.GetScreenSpacePosition()))
	{
		if (!bInteractive)
		{
			PlayDenied();
		}
		else
		{
			// Copied first: a click may rebuild the list this button belongs to.
			const TFunction<void()> Action = InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton ? OnAlternatePressed : OnPressed;
			PlayClick();
			if (Action)
			{
				Action();
			}
		}
	}
	return FReply::Handled().ReleaseMouseCapture();
}

void UTacPressable::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	bHot = true;
	if (bInteractive)
	{
		PlayHover();
	}
	UpdateLook();
	if (OnHoverChanged)
	{
		OnHoverChanged(true);
	}
}

void UTacPressable::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	bHot = false;
	UpdateLook();
	if (OnHoverChanged)
	{
		OnHoverChanged(false);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Button
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacButton::Build()
{
	Label = MakeText(FText::GetEmpty(), ETacFont::Display, 17.f);
	Note = MakeText(FText::GetEmpty(), ETacFont::Body, 11.f, TacStyle::TextDim, ETextJustify::Right);
	Bar = MakeRule(3.f, 20.f, TacStyle::Accent);

	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, Bar, FMargin(0.f, 0.f, 13.f, 0.f), VAlign_Fill);
	Add(Row, Label, FMargin(0.f, 9.f), VAlign_Center, 1.f);
	Add(Row, Note, FMargin(12.f, 0.f, 0.f, 0.f));
	Plate = MakePlate(Row, TacStyle::Plate, FMargin(0.f, 0.f, 16.f, 0.f));
	return Plate;
}

void UTacButton::SetLabel(const FText& Text) { Label->SetText(Text); }
void UTacButton::SetNote(const FText& Text) { Note->SetText(Text); }
void UTacButton::SetFontSize(float Size) { Label->SetFont(TacStyle::GetFont(ETacFont::Display, Size)); }

void UTacButton::SetSymbol(ETacGlyph Glyph, float Size, float Angle)
{
	Symbol = MakeGlyph(Glyph, Size);
	Symbol->SetRenderTransformAngle(Angle);
	UOverlay* Center = Make<UOverlay>();
	Add(Center, Symbol, HAlign_Center, VAlign_Center);
	Plate->SetPadding(FMargin());
	Plate->SetContent(Center);
	UpdateLook();
}

void UTacButton::SetPrimary(bool bInPrimary)
{
	bPrimary = bInPrimary;
	UpdateLook();
}

void UTacButton::UpdateLook()
{
	if (!Plate)
	{
		return;
	}
	const bool bLit = IsInteractive() && (IsHot() || IsSelected());
	FLinearColor Surface = TacStyle::PlateRaised;
	FLinearColor Ink = TacStyle::Text;
	if (!IsInteractive())
	{
		Surface = TacStyle::WithAlpha(TacStyle::PlateRaised, 0.45f);
		Ink = TacStyle::TextFaint;
	}
	else if (bPrimary)
	{
		Surface = IsHot() ? FMath::Lerp(TacStyle::Accent, FLinearColor::White, 0.25f) : TacStyle::Accent;
		Ink = TacStyle::OnAccent;
	}
	else if (bLit)
	{
		Surface = TacStyle::PlateHover;
	}
	Plate->SetBrushColor(Surface);
	if (Symbol)
	{
		Symbol->SetColorAndOpacity(bLit ? TacStyle::Accent : Ink);
	}
	Label->SetColorAndOpacity(FSlateColor(Ink));
	Note->SetColorAndOpacity(FSlateColor(bPrimary && IsInteractive() ? TacStyle::OnAccent : TacStyle::TextDim));
	Bar->SetColorAndOpacity(bLit && !bPrimary ? TacStyle::Accent : FLinearColor::Transparent);
}

// ---------------------------------------------------------------------------------------------------------------------
// Slider
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacSlider::Build()
{
	SetVisibility(ESlateVisibility::Visible);
	return MakeSized(MakeSpace(1.f, 1.f), 260.f, 26.f);
}

void UTacSlider::Setup(float InMin, float InMax, float InStep)
{
	Min = InMin;
	Max = FMath::Max(InMax, InMin + UE_KINDA_SMALL_NUMBER);
	Step = InStep;
}

void UTacSlider::SetValue(float InValue)
{
	Value = FMath::Clamp(InValue, Min, Max);
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UTacSlider::Commit(float NewValue)
{
	const float Snapped = FMath::Clamp(Step > 0.f ? Min + FMath::RoundToFloat((NewValue - Min) / Step) * Step : NewValue, Min, Max);
	if (!FMath::IsNearlyEqual(Snapped, Value))
	{
		SetValue(Snapped);
		if (OnChanged)
		{
			OnChanged(Value);
		}
	}
}

void UTacSlider::SetFromPointer(const FGeometry& Geometry, const FPointerEvent& Event)
{
	const FVector2f Local = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	const float Width = static_cast<float>(Geometry.GetLocalSize().X) - 16.f;
	Commit(FMath::Lerp(Min, Max, FMath::Clamp((Local.X - 8.f) / FMath::Max(Width, 1.f), 0.f, 1.f)));
}

FReply UTacSlider::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	bDragging = true;
	SetFromPointer(InGeometry, InMouseEvent);
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UTacSlider::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragging || !HasMouseCapture())
	{
		return FReply::Unhandled();
	}
	SetFromPointer(InGeometry, InMouseEvent);
	return FReply::Handled();
}

FReply UTacSlider::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	bDragging = false;
	PlayClick();
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UTacSlider::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Only while the cursor rests on the handle's row and shift is held, so scrolling a page never changes settings.
	if (!InMouseEvent.IsShiftDown())
	{
		return FReply::Unhandled();
	}
	Commit(Value + InMouseEvent.GetWheelDelta() * (Step > 0.f ? Step : (Max - Min) * 0.02f));
	return FReply::Handled();
}

int32 UTacSlider::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	FTacPainter Painter(AllottedGeometry, OutDrawElements, LayerId, InWidgetStyle);
	const FVector2f Size(AllottedGeometry.GetLocalSize());
	const float Middle = Size.Y * 0.5f;
	const float Span = Size.X - 16.f;
	const float Filled = Span * (Value - Min) / (Max - Min);
	Painter.Box(FVector2f(8.f, Middle - 1.5f), FVector2f(Span, 3.f), TacStyle::Rule);
	Painter.Box(FVector2f(8.f, Middle - 1.5f), FVector2f(Filled, 3.f), TacStyle::Accent);
	Painter.Raise();
	const bool bLit = bDragging || IsHovered();
	Painter.Box(FVector2f(8.f + Filled - 3.f, Middle - 9.f), FVector2f(6.f, 18.f), bLit ? FLinearColor::White : TacStyle::Text);
	return Painter.GetLayer();
}

// ---------------------------------------------------------------------------------------------------------------------
// Key capture
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacKeyCapture::Build()
{
	Label = MakeText(FText::GetEmpty(), ETacFont::Strong, 12.f, TacStyle::Text, ETextJustify::Center);
	Plate = MakePlate(Label, TacStyle::PlateRaised, FMargin(12.f, 6.f));
	return MakeSized(Plate, 210.f, 0.f);
}

void UTacKeyCapture::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	OnPressed = [this]() { Listen(); };
}

void UTacKeyCapture::SetKey(const FKey& Key)
{
	Current = Key;
	UpdateLook();
}

void UTacKeyCapture::Listen()
{
	bListening = true;
	SetKeyboardFocus();
	UpdateLook();
}

void UTacKeyCapture::Finish(const FKey* Key)
{
	bListening = false;
	if (Key)
	{
		Current = *Key;
		if (OnCaptured)
		{
			OnCaptured(*Key);
		}
	}
	UpdateLook();
}

void UTacKeyCapture::UpdateLook()
{
	if (!Plate)
	{
		return;
	}
	Plate->SetBrushColor(bListening ? TacStyle::Accent : (IsHot() ? TacStyle::PlateHover : TacStyle::PlateRaised));
	Label->SetColorAndOpacity(FSlateColor(bListening ? TacStyle::OnAccent : (Current.IsValid() ? TacStyle::Text : TacStyle::TextFaint)));
	Label->SetText(bListening ? LOCTEXT("Listening", "Press a key") : (Current.IsValid() ? Current.GetDisplayName() : LOCTEXT("Unbound", "Unbound")));
}

FReply UTacKeyCapture::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (!bListening)
	{
		return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
	}
	const FKey Key = InKeyEvent.GetKey();
	const FKey None;
	if (Key == EKeys::Escape)
	{
		Finish(nullptr);
	}
	else
	{
		Finish(Key == EKeys::Delete ? &None : &Key);
	}
	return FReply::Handled().ClearUserFocus();
}

FReply UTacKeyCapture::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bListening)
	{
		const FKey Button = InMouseEvent.GetEffectingButton();
		Finish(&Button);
		return FReply::Handled().ClearUserFocus();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UTacKeyCapture::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bListening)
	{
		const FKey Wheel = InMouseEvent.GetWheelDelta() > 0.f ? EKeys::MouseScrollUp : EKeys::MouseScrollDown;
		Finish(&Wheel);
		return FReply::Handled().ClearUserFocus();
	}
	return FReply::Unhandled();
}

void UTacKeyCapture::NativeOnFocusLost(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusLost(InFocusEvent);
	if (bListening)
	{
		Finish(nullptr);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Choice
// ---------------------------------------------------------------------------------------------------------------------

UWidget* UTacChoice::Build()
{
	const auto MakeArrow = [this](int32 Direction)
	{
		UTacButton* Arrow = Make<UTacButton>();
		Arrow->SetSymbol(ETacGlyph::Chevron, 15.f, -90.f * Direction);		// The symbol itself points down.
		Arrow->OnPressed = [this, Direction]() { Move(Direction); };
		return MakeSized(Arrow, 38.f, 32.f);
	};
	Label = MakeText(FText::GetEmpty(), ETacFont::Strong, 12.f, TacStyle::Text, ETextJustify::Center);
	Pips = Make<UHorizontalBox>();

	UVerticalBox* Middle = Make<UVerticalBox>();
	Add(Middle, Label, FMargin(0.f, 0.f, 0.f, 4.f), HAlign_Center);
	Add(Middle, Pips, FMargin(), HAlign_Center);

	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakeArrow(-1));
	Add(Row, Middle, FMargin(), VAlign_Center, 1.f);
	Add(Row, MakeArrow(1));
	return MakeSized(Row, 300.f, 0.f);
}

void UTacChoice::SetOptions(const TArray<FText>& InOptions, int32 InIndex)
{
	Options = InOptions;
	Pips->ClearChildren();
	// Position marks only while they stay readable.
	for (int32 Option = 0; Option < Options.Num() && Options.Num() <= 12; ++Option)
	{
		Add(Pips, MakeRule(14.f, 2.f), FMargin(2.f, 0.f));
	}
	SetIndex(InIndex);
}

void UTacChoice::SetIndex(int32 InIndex)
{
	Index = Options.Num() > 0 ? FMath::Clamp(InIndex, 0, Options.Num() - 1) : 0;
	Show();
}

void UTacChoice::Move(int32 Direction)
{
	if (Options.Num() == 0)
	{
		return;
	}
	Index = (Index + Direction + Options.Num()) % Options.Num();
	Show();
	if (OnChanged)
	{
		OnChanged(Index);
	}
}

void UTacChoice::Show()
{
	Label->SetText(Options.IsValidIndex(Index) ? Options[Index] : FText::GetEmpty());
	for (int32 Pip = 0; Pip < Pips->GetChildrenCount(); ++Pip)
	{
		CastChecked<UImage>(Pips->GetChildAt(Pip))->SetColorAndOpacity(Pip == Index ? TacStyle::Accent : TacStyle::Rule);
	}
}

#undef LOCTEXT_NAMESPACE
