#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "TacLocalPlayer.generated.h"

/** The person at this computer. */
UCLASS()
class FPSGAME_API UTacLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	/**
	 * The name sent to a server while joining. The engine would send the name of the computer, which is nobody's
	 * business, so it is the name from the profile or a neutral one.
	 */
	virtual FString GetNickname() const override;
};
