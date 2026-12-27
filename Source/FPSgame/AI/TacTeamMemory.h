#pragma once

#include "CoreMinimal.h"
#include "UObject/ObjectKey.h"

/**
 * Opponents one team of bots has actually seen, and where.
 *
 * Decisions of the whole team go through this instead of asking the world, so bots cannot react to somebody nobody has
 * spotted. Pure logic: the caller supplies the time.
 */
class FTacTeamMemory
{
public:
	/** Seconds for which a sighting is still worth acting on. */
	static constexpr double Duration = 5.0;

	/** Records a sighting. True if it is news: the opponent was unknown, or the last sighting is out of date. */
	bool Note(FObjectKey Opponent, const FVector& Location, double Now)
	{
		const FSighting* Known = Sightings.Find(Opponent);
		const bool bNews = !Known || Now - Known->Time > Duration;
		Sightings.Add(Opponent, { Location, Now });
		return bNews;
	}

	/** Known opponents whose last seen position is within Radius. */
	int32 CountNear(const FVector& Location, double Radius, double Now) const
	{
		int32 Count = 0;
		for (const TPair<FObjectKey, FSighting>& Entry : Sightings)
		{
			Count += Now - Entry.Value.Time <= Duration && FVector::DistSquared(Entry.Value.Location, Location) < FMath::Square(Radius) ? 1 : 0;
		}
		return Count;
	}

	void Forget(FObjectKey Opponent) { Sightings.Remove(Opponent); }
	void Reset() { Sightings.Reset(); }

private:
	struct FSighting
	{
		FVector Location;
		double Time;
	};

	TMap<FObjectKey, FSighting> Sightings;
};
