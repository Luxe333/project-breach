#include "Player/TacLocalPlayer.h"

#include "Settings/TacUserSettings.h"

FString UTacLocalPlayer::GetNickname() const
{
	const FString& Chosen = UTacUserSettings::Get().PlayerName;
	return Chosen.IsEmpty() ? FString(TEXT("Player")) : Chosen;
}
