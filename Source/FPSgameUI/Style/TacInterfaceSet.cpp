#include "Style/TacInterfaceSet.h"

#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "FPSgame.h"

UTexture2D* UTacInterfaceSet::FindGlyph(ETacGlyph Glyph) const
{
	const TObjectPtr<UTexture2D>* Found = Glyphs.Find(Glyph);
	return Found ? *Found : nullptr;
}

const UTacInterfaceSet& UTacInterface::Get()
{
	UTacInterface* Interface = GEngine ? GEngine->GetEngineSubsystem<UTacInterface>() : nullptr;
	if (!Interface)
	{
		return *GetDefault<UTacInterfaceSet>();
	}
	if (!Interface->Loaded)
	{
		const TSoftObjectPtr<UTacInterfaceSet>& Source = GetDefault<UTacInterfaceSettings>()->InterfaceSet;
		Interface->Loaded = Source.LoadSynchronous();
		if (!Interface->Loaded)
		{
			UE_LOG(LogTac, Warning, TEXT("Interface set '%s' is missing. Run the content build (Tools/ContentBuild)."), *Source.ToString());
			Interface->Loaded = GetDefault<UTacInterfaceSet>();
		}
	}
	return *Interface->Loaded;
}
