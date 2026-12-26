#include "Style/TacStyle.h"

#include "Core/TacContent.h"
#include "Data/TacInputConfig.h"
#include "Data/TacPresentationSet.h"
#include "Settings/TacProjectSettings.h"
#include "Settings/TacUserSettings.h"
#include "Styling/CoreStyle.h"

#define LOCTEXT_NAMESPACE "TacStyle"

FLinearColor TacStyle::GetSideColor(ETacSide Side)
{
	return Side == ETacSide::None ? TextDim : UTacContent::Get().GetFaction(Side).PrimaryColor;
}

FLinearColor TacStyle::WithAlpha(const FLinearColor& Color, float Alpha)
{
	return Color.CopyWithNewOpacity(Color.A * Alpha);
}

FSlateFontInfo TacStyle::GetFont(ETacFont Font, float Size)
{
	const TCHAR* Typeface = TEXT("Regular");
	int32 Spacing = 0;
	switch (Font)
	{
	case ETacFont::Strong:	Typeface = TEXT("Medium"); break;
	case ETacFont::Display:	Typeface = TEXT("BoldCondensed"); Spacing = 10; break;
	case ETacFont::Label:	Typeface = TEXT("Medium"); Spacing = 110; break;
	case ETacFont::Mono:	Typeface = TEXT("Mono"); break;
	default:				break;
	}
	FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle(Typeface, Size);
	Info.LetterSpacing = Spacing;
	return Info;
}

const FSlateBrush* TacStyle::GetFill()
{
	return FCoreStyle::Get().GetBrush("WhiteBrush");
}

FText TacStyle::FormatFunds(int32 Amount)
{
	return FText::Format(LOCTEXT("Funds", "{0} {1}"), FText::AsNumber(Amount), UTacProjectSettings::Get().CurrencySuffix);
}

FText TacStyle::FormatClock(float Seconds)
{
	if (Seconds < 10.f)
	{
		FNumberFormattingOptions Tenths;
		Tenths.SetMinimumFractionalDigits(1).SetMaximumFractionalDigits(1).SetRoundingMode(ERoundingMode::ToZero);
		return FText::AsNumber(FMath::Max(Seconds, 0.f), &Tenths);
	}
	const int32 Whole = FMath::CeilToInt(Seconds);
	return FText::FromString(FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60));
}

FText TacStyle::DescribeReason(ETacRoundEndReason Reason)
{
	switch (Reason)
	{
	case ETacRoundEndReason::AttackersEliminated:	return LOCTEXT("AttackersOut", "Attackers eliminated");
	case ETacRoundEndReason::DefendersEliminated:	return LOCTEXT("DefendersOut", "Defenders eliminated");
	case ETacRoundEndReason::TimeExpired:			return LOCTEXT("TimeOut", "Time expired");
	case ETacRoundEndReason::BreachCompleted:		return LOCTEXT("Breached", "Facility breached");
	case ETacRoundEndReason::BreachPurged:			return LOCTEXT("Purged", "Breach Core purged");
	case ETacRoundEndReason::Forfeit:				return LOCTEXT("Forfeit", "Forfeit");
	default:										return FText::GetEmpty();
	}
}

FText TacStyle::GetSideName(ETacSide Side)
{
	return Side == ETacSide::None ? LOCTEXT("NoSide", "Observers") : UTacContent::Get().GetFaction(Side).DisplayName;
}

FText TacStyle::GetCategoryName(ETacItemCategory Category)
{
	switch (Category)
	{
	case ETacItemCategory::Sidearm:		return LOCTEXT("Sidearms", "SIDEARMS");
	case ETacItemCategory::Rifle:		return LOCTEXT("Rifles", "RIFLES");
	case ETacItemCategory::SMG:			return LOCTEXT("SMGs", "SMGS");
	case ETacItemCategory::Shotgun:		return LOCTEXT("Shotguns", "SHOTGUNS");
	case ETacItemCategory::Precision:	return LOCTEXT("Precision", "PRECISION");
	case ETacItemCategory::Utility:		return LOCTEXT("Utility", "UTILITY");
	case ETacItemCategory::Armor:		return LOCTEXT("Armor", "ARMOR");
	case ETacItemCategory::Melee:		return LOCTEXT("Melee", "KNIFE");
	default:							return LOCTEXT("Equipment", "EQUIPMENT");
	}
}

FLinearColor TacStyle::GetRarityColor(ETacRarity Rarity)
{
	switch (Rarity)
	{
	case ETacRarity::Swell:		return FLinearColor(FColor(0x4F, 0xC3, 0x8F));
	case ETacRarity::Surge:		return FLinearColor(FColor(0xE3, 0xA7, 0x2F));
	case ETacRarity::Breaker:	return FLinearColor(FColor(0xF2, 0x64, 0x3C));
	case ETacRarity::Maelstrom:	return FLinearColor(FColor(0x9D, 0x8C, 0xFF));
	default:					return FLinearColor(FColor(0x9A, 0xA7, 0xAD));
	}
}

FLinearColor TacStyle::GetRarityColor(ETacRarity Rarity, double Time)
{
	if (Rarity != ETacRarity::Maelstrom)
	{
		return GetRarityColor(Rarity);
	}
	// The top tier drifts between ice and violet.
	const float Mix = 0.5f + 0.5f * FMath::Sin(static_cast<float>(Time) * 1.7f);
	return FMath::Lerp(FLinearColor(FColor(0x5E, 0xE6, 0xFF)), FLinearColor(FColor(0xB4, 0x7C, 0xFF)), Mix);
}

FText TacStyle::FormatCoins(int32 Amount)
{
	return FText::Format(LOCTEXT("Coins", "{0} coins"), FText::AsNumber(Amount));
}

FText TacStyle::GetKeyName(FName BindingName)
{
	const FKey* Override = UTacUserSettings::Get().KeyOverrides.Find(BindingName);
	const FTacKeyBinding* Binding = UTacContent::Get().GetInput().Bindings.FindByPredicate(
		[BindingName](const FTacKeyBinding& Candidate) { return Candidate.BindingName == BindingName; });
	const FKey Key = Override ? *Override : (Binding ? Binding->DefaultKey : FKey());
	return Key.IsValid() ? Key.GetDisplayName(false) : LOCTEXT("Unbound", "unbound");
}

#undef LOCTEXT_NAMESPACE
