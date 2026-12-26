#pragma once

#include "CoreMinimal.h"
#include "Weapons/TacWeapon.h"
#include "TacThrowable.generated.h"

class UTacThrowableDefinition;

/**
 * Hand-held stack of one throwable type. Holding fire readies the throw, releasing it lets go; alt-fire is a short lob.
 * The projectile is spawned and simulated by the server.
 */
UCLASS()
class FPSGAME_API ATacThrowable : public ATacWeapon
{
	GENERATED_BODY()

public:
	const UTacThrowableDefinition* GetThrowable() const;

	int32 GetCount() const { return Count; }
	/** Authority only. */
	void AddCount(int32 Delta) { Count += Delta; }

	bool IsPrimed() const { return bPrimed; }

	/** Server-side throw for bots. */
	void ThrowTowards(const FRotator& Aim, bool bInLob);

	//~ ATacWeapon
	virtual void OnEquipped() override;
	virtual void OnUnequipped() override;
	virtual void StartFire() override { Prime(false); }
	virtual void StopFire() override { Release(); }
	virtual void StartAltFire() override { Prime(true); }
	virtual void StopAltFire() override { Release(); }
	virtual bool CanBeDropped() const override { return true; }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Release point and velocity for an aim direction. Shared by the throw and by bots planning one. */
	static void ComputeThrow(const UTacThrowableDefinition& InDefinition, const FVector& Eye, const FRotator& Aim, const FVector& ThrowerVelocity,
		bool bInLob, FVector& OutLocation, FVector& OutVelocity);

private:
	void Prime(bool bInLob);
	void Release();
	void SendThrow();

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerThrow(FVector_NetQuantize10 Eye, uint16 AimPitch, uint16 AimYaw, bool bInLob);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastThrown();

	UPROPERTY(Replicated)
	int32 Count = 0;

	bool bPrimed = false;
	bool bLob = false;
	bool bThrowPending = false;
	FTimerHandle ReleaseTimer;
};
