#pragma once

#include "CoreMinimal.h"
#include "Weapons/TacGunMath.h"
#include "Weapons/TacWeapon.h"
#include "TacFirearm.generated.h"

class UTacFirearmDefinition;
struct FTacBulletImpact;

/**
 * One trigger event, sent by the owning client.
 *
 * It describes what the shooter was doing, never what was hit. Recoil, spread, hits and damage are all recomputed by
 * the server. Values are quantised here, and the client predicts with the quantised values, so both sides start from
 * bit-identical inputs.
 */
USTRUCT()
struct FTacShotRequest
{
	GENERATED_BODY()

	static constexpr uint8 FlagCrouched = 1 << 0;
	static constexpr uint8 FlagAirborne = 1 << 1;
	static constexpr uint8 FlagScoped = 1 << 2;

	/** Running number of the shot for this weapon. Wraps. */
	UPROPERTY()
	uint16 ShotId = 0;

	/** Weapon clock (TacClock ticks) in the server's time base. Drives recoil recovery and fire-rate checks. */
	UPROPERTY()
	uint32 FireTicks = 0;

	/** Server time of the world state the shooter was looking at. Drives lag compensation. */
	UPROPERTY()
	float ViewTime = 0.f;

	UPROPERTY()
	FVector_NetQuantize10 Origin;

	UPROPERTY()
	uint16 AimPitch = 0;

	UPROPERTY()
	uint16 AimYaw = 0;

	/** Horizontal speed relative to running speed, 0..1 mapped to 0..200. */
	UPROPERTY()
	uint8 SpeedFraction = 0;

	UPROPERTY()
	uint8 Flags = 0;

	void SetAim(const FRotator& Aim);
	FRotator GetAim() const;
};

/** Cosmetic description of a shot for everyone but the shooter. */
USTRUCT()
struct FTacShotEffect
{
	GENERATED_BODY()

	UPROPERTY()
	FVector_NetQuantize Origin;

	UPROPERTY()
	FVector_NetQuantizeNormal Direction;

	/** Lets observers rebuild the same pellet pattern and recoil step locally. */
	UPROPERTY()
	uint32 Seed = 0;
};

/** Authoritative ammunition, replicated to the owner. */
USTRUCT()
struct FTacAmmoState
{
	GENERATED_BODY()

	UPROPERTY()
	uint8 Magazine = 0;

	UPROPERTY()
	uint16 Reserve = 0;

	/** Last shot the server has processed (accepted or not). Lets the client keep in-flight shots subtracted. */
	UPROPERTY()
	uint16 LastShotId = 0;

	/** Number of completed reloads, so a predicted reload is not undone by an older update. */
	UPROPERTY()
	uint8 ReloadSerial = 0;
};

/** Why the server ignored a shot. */
enum class ETacShotRejection : uint8
{
	None,
	NotHeld,
	NotReady,
	PhaseForbids,
	Reloading,
	Empty,
	TooFast,
	BadTimestamp,
	Sprinting
};

/**
 * Hitscan firearm with client prediction and full server authority.
 *
 * Flow of a shot:
 *   owning client   build FTacShotRequest -> predict recoil, tracer, ammo -> ServerFire (reliable)
 *   server          validate -> recompute direction -> rewind hitboxes -> damage -> MulticastShotEffect (unreliable)
 *   other clients   replay the effect from origin, direction and seed
 */
UCLASS()
class FPSGAME_API ATacFirearm : public ATacWeapon
{
	GENERATED_BODY()

public:
	ATacFirearm();

	const UTacFirearmDefinition* GetFirearm() const;

	int32 GetMagazineAmmo() const { return Magazine; }
	int32 GetReserveAmmo() const { return Reserve; }

	/** Authority only: restores ammunition, e.g. from a picked up weapon. */
	void SetAmmo(int32 InMagazine, int32 InReserve);

	/** Spray state recovered to this moment, for camera recoil and the crosshair. */
	FTacSprayState GetCurrentSpray() const;

	/** Counts shots seen on this machine. Presentation code compares it to detect new shots. */
	uint32 GetShotCounter() const { return ShotCounter; }

	/** 1 = no zoom. */
	float GetZoomFactor() const;
	bool HasFullScopeOverlay() const;
	int32 GetRejectedShots() const { return RejectedShots; }

	/** Whether pulling the trigger right now would release a shot, apart from the rate of fire. */
	bool CanFire() const;

	//~ ATacWeapon
	virtual void OnEquipped() override;
	virtual void OnUnequipped() override;
	virtual void StartFire() override;
	virtual void StopFire() override;
	virtual void StartAltFire() override;
	virtual void RequestReload() override;
	virtual bool IsReloading() const override { return bReloading; }
	virtual float GetReloadAlpha() const override;
	virtual bool IsScoped() const override;
	virtual float GetMoveSpeedScale() const override;
	virtual bool CanBeDropped() const override { return true; }
	virtual float GetCurrentSpread() const override;
	virtual void Refill() override;

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void OnDefinitionReady() override;

private:
	//~ Trigger handling on the controlling machine
	bool WantsToFire(double Now) const;
	void UpdateFiring();
	void FireOnce(double ShotTime);
	FTacShotRequest BuildRequest(double ShotTime);
	void UpdateTickEnabled();

	//~ Shot processing
	struct FResolvedShot
	{
		FVector Origin = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		uint32 Seed = 0;
		FTacShooterStance Stance;
	};

	/** Shared by prediction and authority: consumes one step of the spray and returns the resulting direction. */
	FResolvedShot ResolveShot(const FTacShotRequest& Request, const FTacShooterStance& Stance, const FVector& Origin);
	void PredictShot(const FTacShotRequest& Request);
	void AuthorizeShot(const FTacShotRequest& Request, bool bTrusted);
	ETacShotRejection ValidateShot(const FTacShotRequest& Request);
	FTacShooterStance ValidateStance(const FTacShotRequest& Request) const;
	FVector ValidateOrigin(const FTacShotRequest& Request) const;
	void ApplyBulletDamage(const FResolvedShot& Shot, double RewindTime);
	void PlayShotEffects(const FVector& Origin, const FVector& Direction, uint32 Seed);

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerFire(const FTacShotRequest& Request);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastShotEffect(const FTacShotEffect& Effect);

	//~ Reload
	bool CanReload() const;
	void BeginReload();
	void UpdateReload();
	void CompleteReloadStep();
	void CancelReload();

	UFUNCTION(Server, Reliable)
	void ServerReload();

	/** The server refused a predicted reload: drop the prediction and resynchronise. */
	UFUNCTION(Client, Reliable)
	void ClientReloadRefused();

	UFUNCTION()
	void OnRep_ReloadEffect();

	//~ Scope
	void SetScopeLevel(int32 Level);

	UFUNCTION(Server, Reliable)
	void ServerSetScopeLevel(uint8 Level);

	//~ Ammunition
	void PublishAmmo();

	UFUNCTION()
	void OnRep_AmmoState();

private:
	UPROPERTY(ReplicatedUsing = OnRep_AmmoState)
	FTacAmmoState AmmoState;

	/** Seeds the spread. Sent to the owner only: other clients never learn where a player's next bullet will go. */
	UPROPERTY(Replicated)
	uint32 SpreadSalt = 0;

	/** Incremented at every reload start so observers can play the animation. */
	UPROPERTY(ReplicatedUsing = OnRep_ReloadEffect)
	uint8 ReloadEffectCounter = 0;

	/** Working ammunition: authoritative on the server, predicted on the owning client. */
	int32 Magazine = 0;
	int32 Reserve = 0;
	uint8 ReloadSerial = 0;

	FTacSprayState Spray;
	uint32 ShotCounter = 0;
	uint16 LocalShotId = 0;

	//~ Trigger state
	bool bTriggerHeld = false;
	bool bShotQueued = false;
	double ShotQueueExpiry = 0.0;
	int32 BurstRemaining = 0;
	double NextFireTime = 0.0;
	/** Server time minus local time, sampled at the start of a spray so spacing inside a spray is exact. */
	double ClockOffset = 0.0;

	//~ Server-side rate limiting
	double ServerNextFireTime = 0.0;
	int32 ServerBurstShots = 0;
	int32 RejectedShots = 0;

	//~ Reload state
	bool bReloading = false;
	bool bReloadInterrupted = false;
	double ReloadStartTime = 0.0;
	double ReloadEndTime = 0.0;

	//~ Scope state
	int32 ScopeLevel = 0;
	double ScopeReadyTime = 0.0;
	double ScopeSuppressedUntil = 0.0;
};
