#pragma once

#include "Hud/TacHudElement.h"
#include "TacKillFeed.generated.h"

/** Top left: recent eliminations. Entries that involve the player are outlined and stay longer. */
UCLASS()
class FPSGAMEUI_API UTacKillFeed : public UTacHudElement
{
	GENERATED_BODY()

public:
	void Push(const FTacKillEvent& Event);
	void Clear();

	virtual void Refresh(const FTacHudContext& Context, float DeltaSeconds) override;

protected:
	virtual UWidget* Build() override;

private:
	struct FEntry
	{
		TWeakObjectPtr<UWidget> Row;
		double Expires = 0.0;
	};

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Rows;

	TArray<FEntry> Entries;
};
