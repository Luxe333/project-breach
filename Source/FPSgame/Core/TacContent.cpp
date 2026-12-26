#include "Core/TacContent.h"

#include "Cosmetics/TacCosmetics.h"
#include "Data/TacHitboxSet.h"
#include "Data/TacInputConfig.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Data/TacMovementConfig.h"
#include "Data/TacPresentationSet.h"
#include "Engine/Engine.h"
#include "FPSgame.h"
#include "Settings/TacProjectSettings.h"

UTacContent& UTacContent::Get()
{
	UTacContent* Content = GEngine ? GEngine->GetEngineSubsystem<UTacContent>() : nullptr;
	checkf(Content, TEXT("Content requested before the engine was initialised"));
	return *Content;
}

template <typename T>
const T& UTacContent::Resolve(TObjectPtr<const T>& Cache, const TSoftObjectPtr<T>& Source)
{
	if (!Cache)
	{
		Cache = Source.LoadSynchronous();
		if (!Cache)
		{
			UE_LOG(LogTac, Warning, TEXT("%s asset '%s' is missing, using class defaults. Run the content build (Tools/ContentBuild)."),
				*T::StaticClass()->GetName(), *Source.ToString());
			Cache = GetDefault<T>();
		}
	}
	return *Cache;
}

const UTacItemCatalog& UTacContent::GetCatalog() { return Resolve(Catalog, UTacProjectSettings::Get().ItemCatalog); }
const UTacMatchRules& UTacContent::GetDefaultRules() { return Resolve(Rules, UTacProjectSettings::Get().DefaultRules); }
const UTacMovementConfig& UTacContent::GetMovement() { return Resolve(Movement, UTacProjectSettings::Get().Movement); }
const UTacInputConfig& UTacContent::GetInput() { return Resolve(Input, UTacProjectSettings::Get().Input); }
const UTacPresentationSet& UTacContent::GetPresentation() { return Resolve(Presentation, UTacProjectSettings::Get().Presentation); }
const UTacSurfaceLibrary& UTacContent::GetSurfaces() { return Resolve(Surfaces, UTacProjectSettings::Get().Surfaces); }
const UTacHitboxSet& UTacContent::GetHitboxes() { return Resolve(Hitboxes, UTacProjectSettings::Get().Hitboxes); }
const UTacCosmeticsCatalog& UTacContent::GetCosmetics() { return Resolve(Cosmetics, UTacProjectSettings::Get().Cosmetics); }

const UTacFactionDefinition& UTacContent::GetFaction(ETacSide Side)
{
	return Side == ETacSide::Defense
		? Resolve(DefenseFaction, UTacProjectSettings::Get().DefenseFaction)
		: Resolve(AttackFaction, UTacProjectSettings::Get().AttackFaction);
}
