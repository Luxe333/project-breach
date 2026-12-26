#pragma once

#include "Core/TacTypes.h"
#include "Cosmetics/TacCosmetics.h"
#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"

/** Faces of the one type family in use. Display is for numerals and titles, Label for small spaced capitals. */
enum class ETacFont : uint8
{
	Body,
	Strong,
	Display,
	Label,
	Mono
};

/**
 * The visual language of the interface, "harbour instruments": dark translucent plates, hairline rules, condensed
 * numerals and one accent per side. Colour always means something: side, warning or selection. Every widget takes its
 * colours, type and spacing from here, so a restyle touches one file.
 */
namespace TacStyle
{
	//~ Surfaces
	inline const FLinearColor Plate(FColor(0x0B, 0x13, 0x18, 0xC8));
	inline const FLinearColor PlateSolid(FColor(0x0E, 0x18, 0x1E, 0xF4));
	inline const FLinearColor PlateRaised(FColor(0x1A, 0x29, 0x31, 0xE6));
	inline const FLinearColor PlateHover(FColor(0x26, 0x3B, 0x45, 0xF0));
	inline const FLinearColor Scrim(FColor(0x05, 0x0A, 0x0D, 0xB8));
	inline const FLinearColor Rule(FColor(0x4A, 0x62, 0x6C, 0x90));

	//~ Ink
	inline const FLinearColor Text(FColor(0xE8, 0xEE, 0xEC));
	inline const FLinearColor TextDim(FColor(0x93, 0xA6, 0xAC));
	inline const FLinearColor TextFaint(FColor(0x5C, 0x70, 0x78));
	inline const FLinearColor OnAccent(FColor(0x0A, 0x10, 0x13));

	//~ Meaning
	inline const FLinearColor Accent(FColor(0x35, 0xD0, 0xC8));
	inline const FLinearColor Amber(FColor(0xFF, 0xA6, 0x3A));
	inline const FLinearColor Danger(FColor(0xF2, 0x55, 0x3F));
	inline const FLinearColor Good(FColor(0x7C, 0xDF, 0x9E));

	/** Edge distance of HUD clusters at 1080p. */
	constexpr float ScreenMargin = 32.f;
	constexpr float Gap = 8.f;

	/** Colour of a side, taken from the faction asset. */
	FLinearColor GetSideColor(ETacSide Side);

	/** The same colour with its opacity scaled. */
	FLinearColor WithAlpha(const FLinearColor& Color, float Alpha);

	FSlateFontInfo GetFont(ETacFont Font, float Size);

	/** Plain rectangle. Colour is applied as a tint. */
	const FSlateBrush* GetFill();

	//~ Formatting
	FText FormatFunds(int32 Amount);
	/** 1:05, or 9.4 for the last ten seconds. */
	FText FormatClock(float Seconds);
	FText DescribeReason(ETacRoundEndReason Reason);
	FText GetSideName(ETacSide Side);
	FText GetCategoryName(ETacItemCategory Category);

	/** Steel, sea green, brass, signal coral, then a drifting ice-violet for the top tier. */
	FLinearColor GetRarityColor(ETacRarity Rarity);
	/** The same, animated where the tier is animated. */
	FLinearColor GetRarityColor(ETacRarity Rarity, double Time);
	FText FormatCoins(int32 Amount);

	/** Key currently bound to an action, e.g. "E". */
	FText GetKeyName(FName BindingName);
}
