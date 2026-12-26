#include "Data/TacPresentationSet.h"

UTacSurfaceLibrary::UTacSurfaceLibrary()
{
	// Ballistic defaults. The content build only adds effects and sounds, so penetration works even without any art.
	const auto Add = [this](EPhysicalSurface Surface, float Resistance, float LossPerCm)
	{
		FTacSurfaceResponse& Entry = Surfaces.AddDefaulted_GetRef();
		Entry.Surface = Surface;
		Entry.PenetrationResistance = Resistance;
		Entry.DamageLossPerCm = LossPerCm;
	};
	Add(TacSurface::Default, 1.f, 0.022f);
	Add(TacSurface::Concrete, 1.f, 0.024f);
	Add(TacSurface::SolidMetal, 100.f, 1.f);
	Add(TacSurface::SheetMetal, 1.4f, 0.03f);
	Add(TacSurface::Wood, 0.3f, 0.009f);
	Add(TacSurface::Glass, 0.1f, 0.01f);
	Add(TacSurface::Dirt, 1.6f, 0.03f);
	Add(TacSurface::Water, 1.f, 0.02f);
	Add(TacSurface::Flesh, 0.6f, 0.012f);
	Add(TacSurface::Rubber, 0.4f, 0.01f);
	Add(TacSurface::Grate, 0.15f, 0.02f);
}

const FTacSurfaceResponse& UTacSurfaceLibrary::Find(EPhysicalSurface Surface) const
{
	const FTacSurfaceResponse* Fallback = nullptr;
	for (const FTacSurfaceResponse& Entry : Surfaces)
	{
		if (Entry.Surface == Surface)
		{
			return Entry;
		}
		if (Entry.Surface == SurfaceType_Default)
		{
			Fallback = &Entry;
		}
	}
	static const FTacSurfaceResponse Empty;
	return Fallback ? *Fallback : Empty;
}

USoundBase* UTacPresentationSet::FindCue(const FGameplayTag& Tag) const
{
	const FTacCue* Cue = Cues.FindByPredicate([&Tag](const FTacCue& Entry) { return Entry.Tag == Tag; });
	return Cue ? Cue->Sound : nullptr;
}
