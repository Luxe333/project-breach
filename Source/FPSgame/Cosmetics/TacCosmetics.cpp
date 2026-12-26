#include "Cosmetics/TacCosmetics.h"

#include "Components/MeshComponent.h"
#include "Data/TacItemDefinition.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "TacCosmetics"

// ---------------------------------------------------------------------------------------------------------------------
// Case
// ---------------------------------------------------------------------------------------------------------------------

UTacCaseDefinition::UTacCaseDefinition()
{
	// One in four is better than the common tier; the top tier turns up about once every sixty cases.
	RarityWeights = { 62.f, 23.f, 10.f, 3.4f, 1.6f };
}

TArray<float> UTacCaseDefinition::GetOdds() const
{
	TArray<float> Odds;
	Odds.SetNumZeroed(static_cast<int32>(ETacRarity::Count));
	float Total = 0.f;
	for (int32 Tier = 0; Tier < Odds.Num(); ++Tier)
	{
		const bool bStocked = Skins.ContainsByPredicate([Tier](const UTacSkinDefinition* Skin) { return Skin && static_cast<int32>(Skin->Rarity) == Tier; });
		Odds[Tier] = bStocked && RarityWeights.IsValidIndex(Tier) ? FMath::Max(0.f, RarityWeights[Tier]) : 0.f;
		Total += Odds[Tier];
	}
	for (float& Chance : Odds)
	{
		Chance = Total > 0.f ? Chance / Total : 0.f;
	}
	return Odds;
}

const UTacSkinDefinition* UTacCaseDefinition::Roll(FRandomStream& Random) const
{
	const TArray<float> Odds = GetOdds();
	float Pick = Random.GetFraction();
	int32 Tier = INDEX_NONE;
	for (int32 Index = 0; Index < Odds.Num(); ++Index)
	{
		if (Odds[Index] <= 0.f)
		{
			continue;
		}
		Tier = Index;	// The last stocked tier also catches rounding at the very top.
		if (Pick < Odds[Index])
		{
			break;
		}
		Pick -= Odds[Index];
	}
	if (Tier == INDEX_NONE)
	{
		return nullptr;
	}
	TArray<const UTacSkinDefinition*, TInlineAllocator<16>> Candidates;
	for (const UTacSkinDefinition* Skin : Skins)
	{
		if (Skin && static_cast<int32>(Skin->Rarity) == Tier)
		{
			Candidates.Add(Skin);
		}
	}
	return Candidates[Random.RandRange(0, Candidates.Num() - 1)];
}

#if WITH_EDITOR
EDataValidationResult UTacCaseDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Skins.Num() == 0 || Skins.Contains(nullptr))
	{
		Context.AddError(LOCTEXT("EmptyCase", "A case needs at least one finish and no empty entries."));
		Result = EDataValidationResult::Invalid;
	}
	if (RarityWeights.Num() != static_cast<int32>(ETacRarity::Count))
	{
		Context.AddError(LOCTEXT("Weights", "RarityWeights needs one entry per rarity."));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Catalog
// ---------------------------------------------------------------------------------------------------------------------

UTacCosmeticsCatalog::UTacCosmeticsCatalog()
{
	ScrapValues = { 4, 10, 22, 45, 120 };
}

uint16 UTacCosmeticsCatalog::IndexOf(const UTacSkinDefinition* Skin) const
{
	const int32 Index = Skin ? Skins.IndexOfByKey(Skin) : INDEX_NONE;
	return Index != INDEX_NONE && Index < NoSkin ? static_cast<uint16>(Index) : NoSkin;
}

const UTacSkinDefinition* UTacCosmeticsCatalog::FindSkin(FName AssetName) const
{
	const TObjectPtr<UTacSkinDefinition>* Found = Skins.FindByPredicate([AssetName](const UTacSkinDefinition* Skin) { return Skin && Skin->GetFName() == AssetName; });
	return Found ? Found->Get() : nullptr;
}

const UTacCaseDefinition* UTacCosmeticsCatalog::FindCase(FName AssetName) const
{
	const TObjectPtr<UTacCaseDefinition>* Found = Cases.FindByPredicate([AssetName](const UTacCaseDefinition* Case) { return Case && Case->GetFName() == AssetName; });
	return Found ? Found->Get() : nullptr;
}

int32 UTacCosmeticsCatalog::ComputeRoundCoins(int32 Kills) const
{
	return FMath::Min(RoundCoins + CoinsPerKill * FMath::Max(0, Kills), FMath::Max(RoundCoins, MaxRoundCoins));
}

int32 UTacCosmeticsCatalog::GetScrapValue(ETacRarity Rarity) const
{
	const int32 Tier = static_cast<int32>(Rarity);
	return ScrapValues.IsValidIndex(Tier) ? FMath::Max(0, ScrapValues[Tier]) : 0;
}

#if WITH_EDITOR
EDataValidationResult UTacCosmeticsCatalog::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (Skins.Num() >= NoSkin)
	{
		Context.AddError(LOCTEXT("TooMany", "Too many finishes for the 16-bit network index."));
		Result = EDataValidationResult::Invalid;
	}
	for (const UTacSkinDefinition* Skin : Skins)
	{
		if (!Skin || !Skin->Weapon)
		{
			Context.AddError(LOCTEXT("NoWeapon", "Every finish needs a weapon."));
			Result = EDataValidationResult::Invalid;
		}
	}
	for (const UTacCaseDefinition* Case : Cases)
	{
		for (const UTacSkinDefinition* Skin : Case ? Case->Skins : TArray<TObjectPtr<UTacSkinDefinition>>())
		{
			if (!Skins.Contains(Skin))
			{
				Context.AddError(FText::Format(LOCTEXT("Unlisted", "{0} holds a finish that is not in the catalog."), FText::FromName(Case->GetFName())));
				Result = EDataValidationResult::Invalid;
			}
		}
	}
	return Result;
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------------------------------------------------

FText TacCosmetics::GetRarityName(ETacRarity Rarity)
{
	switch (Rarity)
	{
	case ETacRarity::Ripple:	return LOCTEXT("Ripple", "Ripple");
	case ETacRarity::Swell:		return LOCTEXT("Swell", "Swell");
	case ETacRarity::Surge:		return LOCTEXT("Surge", "Surge");
	case ETacRarity::Breaker:	return LOCTEXT("Breaker", "Breaker");
	case ETacRarity::Maelstrom:	return LOCTEXT("Maelstrom", "Maelstrom");
	default:					return FText::GetEmpty();
	}
}

void TacCosmetics::ApplySkin(const UTacSkinDefinition* Skin, TConstArrayView<UMeshComponent*> Meshes)
{
	for (UMeshComponent* Mesh : Meshes)
	{
		if (!Mesh)
		{
			continue;
		}
		// Null overrides fall back to the mesh's own materials, which is the standard finish.
		const int32 Slots = Mesh->GetNumMaterials();
		for (int32 Slot = 0; Slot < Slots; ++Slot)
		{
			Mesh->SetMaterial(Slot, Skin && Skin->Materials.IsValidIndex(Slot) ? Skin->Materials[Slot].Get() : nullptr);
		}
	}
}

#undef LOCTEXT_NAMESPACE
