#include "Widgets/TacWidget.h"

#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Player/TacPlayerController.h"

void UTacWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	if (UWidget* Root = Build())
	{
		WidgetTree->RootWidget = Root;
	}
}

ATacPlayerController* UTacWidget::GetMatchController() const
{
	return GetOwningPlayer<ATacPlayerController>();
}

ATacGameState* UTacWidget::GetMatchState() const
{
	return GetWorld() ? GetWorld()->GetGameState<ATacGameState>() : nullptr;
}

ATacPlayerState* UTacWidget::GetMatchPlayer() const
{
	return GetOwningPlayerState<ATacPlayerState>();
}

// ---------------------------------------------------------------------------------------------------------------------
// Parts
// ---------------------------------------------------------------------------------------------------------------------

UTextBlock* UTacWidget::MakeText(const FText& Text, ETacFont Font, float Size, const FLinearColor& Color, ETextJustify::Type Justify)
{
	UTextBlock* Block = Make<UTextBlock>();
	Block->SetText(Text);
	Block->SetFont(TacStyle::GetFont(Font, Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetJustification(Justify);
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Block;
}

UTextBlock* UTacWidget::MakeParagraph(const FText& Text, float Size, float Width, const FLinearColor& Color)
{
	UTextBlock* Block = MakeText(Text, ETacFont::Body, Size, Color);
	Block->SetWrapTextAt(Width);
	return Block;
}

void UTacWidget::SetImageSize(UImage& Image, float Width, float Height)
{
	// UImage::SetDesiredSizeOverride only works once the Slate widget exists, the brush always does.
	FSlateBrush Brush = Image.GetBrush();
	Brush.ImageSize = FVector2f(Width, Height);
	Image.SetBrush(Brush);
}

UBorder* UTacWidget::MakePlate(UWidget* Content, const FLinearColor& Color, const FMargin& Inset)
{
	UBorder* Plate = Make<UBorder>();
	Plate->SetBrush(*TacStyle::GetFill());
	Plate->SetBrushColor(Color);
	Plate->SetPadding(Inset);
	if (Content)
	{
		Plate->SetContent(Content);
	}
	return Plate;
}

UImage* UTacWidget::MakeGlyph(ETacGlyph Glyph, float Size, const FLinearColor& Color)
{
	UImage* Image = Make<UImage>();
	SetImageSize(*Image, Size, Size);
	SetGlyph(*Image, Glyph, Color);
	return Image;
}

void UTacWidget::SetGlyph(UImage& Image, ETacGlyph Glyph, const FLinearColor& Color)
{
	Image.SetBrushFromTexture(UTacInterface::Get().FindGlyph(Glyph));
	Image.SetColorAndOpacity(Color);
	Image.SetVisibility(Glyph == ETacGlyph::None ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

UImage* UTacWidget::MakeItemIcon(float Height, const FLinearColor& Color)
{
	UImage* Image = Make<UImage>();
	Image->SetColorAndOpacity(Color);
	Image->SetVisibility(ESlateVisibility::Collapsed);
	SetImageSize(*Image, Height * 8.f / 3.f, Height);
	return Image;
}

void UTacWidget::SetItemIcon(UImage& Image, const UTacItemDefinition* Item, float Height)
{
	UTexture2D* Icon = Item ? Item->Icon : nullptr;
	SetShown(Image, Icon != nullptr);
	if (Icon)
	{
		// Square icons stay square, silhouettes keep their width.
		// The imported size is right even while the texture itself is still streaming in.
		const FIntPoint Pixels = Icon->GetImportedSize();
		const float Aspect = static_cast<float>(FMath::Max(1, Pixels.X)) / FMath::Max(1, Pixels.Y);
		SetImageSize(Image, Height * Aspect, Height);
		Image.SetBrushFromTexture(Icon);
	}
}

void UTacWidget::SetSkinIcon(UImage& Image, const UTacItemDefinition* Item, const UTacSkinDefinition* Skin, float Height)
{
	SetItemIcon(Image, Item, Height);
	if (Item && Item->Icon && Skin && Skin->Swatch)
	{
		const FVector2D Size = Image.GetBrush().ImageSize;
		Image.SetBrushFromMaterial(Skin->Swatch);
		SetImageSize(Image, Size.X, Size.Y);
		Image.SetColorAndOpacity(FLinearColor::White);
	}
}

UImage* UTacWidget::MakeRule(float Width, float Height, const FLinearColor& Color)
{
	UImage* Rule = Make<UImage>();
	Rule->SetBrush(*TacStyle::GetFill());
	Rule->SetColorAndOpacity(Color);
	SetImageSize(*Rule, Width, Height);
	Rule->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Rule;
}

UImage* UTacWidget::MakeHatch(const FLinearColor& Color)
{
	UImage* Image = Make<UImage>();
	FSlateBrush Brush;
	Brush.SetResourceObject(UTacInterface::Get().Hatch);
	Brush.ImageSize = FVector2f(32.f, 32.f);
	Brush.Tiling = ESlateBrushTileType::Both;
	Image->SetBrush(Brush);
	Image->SetColorAndOpacity(Color);
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	return Image;
}

USizeBox* UTacWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* Box = Make<USizeBox>();
	if (Width > 0.f)
	{
		Box->SetWidthOverride(Width);
	}
	if (Height > 0.f)
	{
		Box->SetHeightOverride(Height);
	}
	if (Content)
	{
		Box->AddChild(Content);
	}
	return Box;
}

UWidget* UTacWidget::MakeSpace(float Width, float Height)
{
	USpacer* Space = Make<USpacer>();
	Space->SetSize(FVector2D(Width, Height));
	return Space;
}

void UTacWidget::SetShown(UWidget& Widget, bool bShown)
{
	const ESlateVisibility Wanted = bShown ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed;
	if (Widget.GetVisibility() != Wanted)
	{
		Widget.SetVisibility(Wanted);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------------------------------------------------

UVerticalBoxSlot* UTacWidget::Add(UVerticalBox* Box, UWidget* Child, const FMargin& Padding, EHorizontalAlignment Horizontal, float Fill)
{
	UVerticalBoxSlot* NewSlot = Box->AddChildToVerticalBox(Child);
	NewSlot->SetPadding(Padding);
	NewSlot->SetHorizontalAlignment(Horizontal);
	if (Fill > 0.f)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Fill;
		NewSlot->SetSize(Size);
	}
	return NewSlot;
}

UHorizontalBoxSlot* UTacWidget::Add(UHorizontalBox* Box, UWidget* Child, const FMargin& Padding, EVerticalAlignment Vertical, float Fill)
{
	UHorizontalBoxSlot* NewSlot = Box->AddChildToHorizontalBox(Child);
	NewSlot->SetPadding(Padding);
	NewSlot->SetVerticalAlignment(Vertical);
	if (Fill > 0.f)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Fill;
		NewSlot->SetSize(Size);
	}
	return NewSlot;
}

UOverlaySlot* UTacWidget::Add(UOverlay* Overlay, UWidget* Child, EHorizontalAlignment Horizontal, EVerticalAlignment Vertical, const FMargin& Padding)
{
	UOverlaySlot* NewSlot = Overlay->AddChildToOverlay(Child);
	NewSlot->SetHorizontalAlignment(Horizontal);
	NewSlot->SetVerticalAlignment(Vertical);
	NewSlot->SetPadding(Padding);
	return NewSlot;
}

UCanvasPanelSlot* UTacWidget::Place(UCanvasPanel* Canvas, UWidget* Child, const FVector2D& Anchor, const FVector2D& Alignment, const FVector2D& Position)
{
	UCanvasPanelSlot* NewSlot = Canvas->AddChildToCanvas(Child);
	NewSlot->SetAnchors(FAnchors(static_cast<float>(Anchor.X), static_cast<float>(Anchor.Y)));
	NewSlot->SetAlignment(Alignment);
	NewSlot->SetAutoSize(true);
	NewSlot->SetPosition(Position);
	return NewSlot;
}

UCanvasPanelSlot* UTacWidget::Stretch(UCanvasPanel* Canvas, UWidget* Child)
{
	UCanvasPanelSlot* NewSlot = Canvas->AddChildToCanvas(Child);
	NewSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	NewSlot->SetOffsets(FMargin());
	return NewSlot;
}

// ---------------------------------------------------------------------------------------------------------------------
// Sound
// ---------------------------------------------------------------------------------------------------------------------

void UTacWidget::PlayClick() const { UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().UIClick); }
void UTacWidget::PlayHover() const { UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().UIHover); }
void UTacWidget::PlayDenied() const { UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().UIDenied); }
void UTacWidget::PlayPurchase() const { UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().UIPurchase); }
