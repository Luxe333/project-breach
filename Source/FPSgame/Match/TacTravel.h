#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPath.h"

class APlayerController;

/** How a player wants to play. Turned into a travel URL in exactly one place, so no option name is ever repeated. */
struct FPSGAME_API FTacMatchSetup
{
	FSoftObjectPath Map;

	/** Asset name in /Game/Tac/Data/Rules. Empty = project default. */
	FString Rules;

	/** Bots fill both teams up to this size. */
	int32 BotsPerTeam = 5;

	/** 0 easy, 1 normal, 2 hard. */
	int32 BotSkill = 1;

	/** Accept players from the network (listen server). */
	bool bHost = false;

	/** Only used while hosting. Empty = open lobby. */
	FString Password;

	/** Record a replay of the match. */
	bool bRecord = false;

	/** The part of the URL after the map, without a leading question mark. Covered by unit tests. */
	FString ToOptions() const;
};

/** Changing between the menu and matches. */
namespace TacTravel
{
	/** Removes everything that has a meaning in a URL, so user input can never add options of its own. */
	FPSGAME_API FString Sanitize(const FString& Input);

	FPSGAME_API void ToMenu(const UObject* Context);
	FPSGAME_API void StartMatch(const UObject* Context, const FTacMatchSetup& Setup);

	/** Address: host or host:port. Returns false if it is not usable. */
	FPSGAME_API bool Join(APlayerController& Controller, const FString& Address, const FString& Password);
}
