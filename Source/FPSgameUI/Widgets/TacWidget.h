#pragma once

#include "Blueprint/UserWidget.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Blueprint/WidgetTree.h"
#include "CoreMinimal.h"
#include "Style/TacInterfaceSet.h"
#include "Style/TacStyle.h"
#include "TacWidget.generated.h"

class ATacCharacter;
class ATacGameState;
class ATacPlayerController;
class ATacPlayerState;
class UTacItemDefinition;
class UTacSkinDefinition;

/** Remembers the last value shown, so text is only formatted and laid out when it really changes. */
template <typename T>
struct TTacShown
{
	bool Update(const T& New)
	{
		if (bValid && Value == New)
		{
			return false;
		}
		Value = New;
		bValid = true;
		return true;
	}

	void Invalidate() { bValid = false; }

private:
	T Value = T();
	bool bValid = false;
};

/**
 * Base of every screen and HUD element.
 *
 * Layout is written in C++ from ordinary UMG parts. That keeps the interface reviewable and free of binary assets;
 * a designer can still subclass any of these in a Widget Blueprint. Subclasses implement Build() and style everything
 * through TacStyle.
 */
UCLASS(Abstract)
class FPSGAMEUI_API UTacWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	/** Creates the content and returns its root. Called exactly once. Null for widgets that only paint. */
	virtual UWidget* Build() { return nullptr; }

	virtual void NativeOnInitialized() override;

	//~ The match, all of which may be null for a moment while joining
	ATacPlayerController* GetMatchController() const;
	ATacGameState* GetMatchState() const;
	ATacPlayerState* GetMatchPlayer() const;

	//~ Parts
	template <typename T>
	T* Make()
	{
		return WidgetTree->ConstructWidget<T>(T::StaticClass());
	}

	UTextBlock* MakeText(const FText& Text, ETacFont Font, float Size, const FLinearColor& Color = TacStyle::Text, ETextJustify::Type Justify = ETextJustify::Left);
	/** Running text. Wraps at a fixed width, so the layout is right from the first frame on. */
	UTextBlock* MakeParagraph(const FText& Text, float Size, float Width, const FLinearColor& Color = TacStyle::TextDim);
	UBorder* MakePlate(UWidget* Content, const FLinearColor& Color = TacStyle::Plate, const FMargin& Inset = FMargin(14.f, 10.f));
	UImage* MakeGlyph(ETacGlyph Glyph, float Size, const FLinearColor& Color = TacStyle::Text);
	/** Empty picture to be filled with SetItemIcon. Keeps the 8:3 format of weapon silhouettes. */
	UImage* MakeItemIcon(float Height, const FLinearColor& Color = TacStyle::Text);
	UImage* MakeRule(float Width, float Height, const FLinearColor& Color = TacStyle::Rule);
	UImage* MakeHatch(const FLinearColor& Color);
	/** Zero leaves the dimension to the content. */
	USizeBox* MakeSized(UWidget* Content, float Width, float Height);
	UWidget* MakeSpace(float Width, float Height);

	static void SetImageSize(UImage& Image, float Width, float Height);
	static void SetGlyph(UImage& Image, ETacGlyph Glyph, const FLinearColor& Color);
	static void SetItemIcon(UImage& Image, const UTacItemDefinition* Item, float Height);
	/** A weapon in a finish: the finish's patterned silhouette, or the plain icon (tinted by the image) for the standard look. */
	static void SetSkinIcon(UImage& Image, const UTacItemDefinition* Item, const UTacSkinDefinition* Skin, float Height);
	static void SetShown(UWidget& Widget, bool bShown);

	//~ Layout shorthands. Fill > 0 takes a share of the remaining space.
	static UVerticalBoxSlot* Add(UVerticalBox* Box, UWidget* Child, const FMargin& Padding = FMargin(), EHorizontalAlignment Horizontal = HAlign_Fill, float Fill = 0.f);
	static UHorizontalBoxSlot* Add(UHorizontalBox* Box, UWidget* Child, const FMargin& Padding = FMargin(), EVerticalAlignment Vertical = VAlign_Center, float Fill = 0.f);
	static UOverlaySlot* Add(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment Horizontal = HAlign_Fill, EVerticalAlignment Vertical = VAlign_Fill, const FMargin& Padding = FMargin());
	/** Sized by its content and pinned to a point of the canvas. */
	static UCanvasPanelSlot* Place(UCanvasPanel* Canvas, UWidget* Child, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Position);
	static UCanvasPanelSlot* Stretch(UCanvasPanel* Canvas, UWidget* Child);

	/** Interface sounds are optional content. */
	void PlayClick() const;
	void PlayHover() const;
	void PlayDenied() const;
	void PlayPurchase() const;
};
