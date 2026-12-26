#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "TacScriptRunner.generated.h"

/**
 * Plays a running game from a text file, for smoke tests, soak tests and screenshots. Not available in Shipping.
 *
 *   FPSgame.exe ... -TacScript=C:/path/script.txt
 *
 * Every line is "<seconds since start> <command>". Lines may be in any order, # starts a comment. Commands:
 *   press <Key> [seconds]	holds a key or mouse button, routed like real input (menus first, then the game)
 *   look <right> <down>	mouse movement in counts
 *   click <x> <y>			left click at a position given as a share of the window, e.g. click 0.5 0.5
 *   hover <x> <y>			moves the cursor there
 *   snipe [moving]		points the view at the belly of the nearest enemy exactly where it is drawn right now and
 *							fires one shot, or does nothing if there is nobody.
 *							Used to prove that a lagged player hits what they see.
 *   type <text>			types into the focused text field
 *   record <name>			records everything audible until "record stop", into Saved/BouncedWavFiles/<name>.wav. Together
 *							with -DeterministicAudio sound can be checked without a sound card.
 *   place <x> <y> <yaw>	puts the player's character at x, y (metres) facing yaw, standing still. Offline only.
 *   speed <label>			logs horizontal speed and movement mode of the player's character
 *   measure <seconds> <name>	logs frame rate, 1% low and thread times of the coming seconds
 *   anything else			is executed as a console command
 */
UCLASS()
class FPSGAME_API UTacScriptRunner : public UGameInstanceSubsystem, public FTickableGameObject
{
	GENERATED_BODY()

public:
	//~ USubsystem
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	//~ FTickableGameObject
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return !IsTemplate() && (Next < Steps.Num() || Held.Num() > 0 || Measurement.IsSet()); }
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual UWorld* GetTickableGameObjectWorld() const override { return GetWorld(); }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTacScriptRunner, STATGROUP_Tickables); }

private:
	struct FStep
	{
		double Time = 0.0;
		FString Command;
	};

	struct FHeldKey
	{
		FKey Key;
		double ReleaseTime = 0.0;
	};

	/** Frame times while a measurement runs. */
	struct FMeasurement
	{
		FString Name;
		double EndTime = 0.0;
		TArray<float> FrameTimes;
		double GameThread = 0.0;
		double RenderThread = 0.0;
		double Gpu = 0.0;
	};

	void Execute(const FString& Command);
	void UpdateMeasurement(float DeltaTime);
	void SendKey(const FKey& Key, bool bDown);
	void Look(float Right, float Down);
	void Snipe(bool bMovingOnly);
	void Point(float X, float Y, bool bClick);

	TArray<FStep> Steps;
	TArray<FHeldKey> Held;
	TOptional<FMeasurement> Measurement;
	FString Recording;
	int32 Next = 0;
	/** Set by the first tick, so loading the first map does not eat into the script. */
	double StartTime = -1.0;
};
