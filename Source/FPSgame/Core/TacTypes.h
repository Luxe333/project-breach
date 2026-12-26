#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "TacTypes.generated.h"

/**
 * Persistent group of players. A team keeps its score for the whole match while its side swaps at half-time.
 */
UENUM(BlueprintType)
enum class ETacTeam : uint8
{
	None,
	One,
	Two,
	Spectator
};

/** Role a team currently plays. The two factions are tied to sides, not teams. */
UENUM(BlueprintType)
enum class ETacSide : uint8
{
	None,
	Attack,		// CUTWATER: seats the Breach Core.
	Defense		// TIDEWALL: holds the facilities and purges the Core.
};

UENUM(BlueprintType)
enum class ETacMatchPhase : uint8
{
	WaitingForPlayers,
	Warmup,
	Staging,	// Frozen purchase phase at the start of a round.
	Live,		// Round in progress, Core not seated.
	Breach,		// Core seated and counting down.
	Debrief,	// Round decided, short epilogue.
	Halftime,
	MatchOver
};

UENUM(BlueprintType)
enum class ETacRoundEndReason : uint8
{
	None,
	AttackersEliminated,
	DefendersEliminated,
	TimeExpired,
	BreachCompleted,
	BreachPurged,
	Forfeit
};

UENUM(BlueprintType)
enum class ETacHitRegion : uint8
{
	None,
	Head,
	Chest,
	Abdomen,
	Arm,
	Leg
};

UENUM(BlueprintType)
enum class ETacItemCategory : uint8
{
	Sidearm,
	Rifle,
	SMG,
	Shotgun,
	Precision,
	Utility,
	Armor,
	Equipment,
	Melee
};

/** Inventory slot an item occupies. The numeric order is also the order of the number-row keys. */
UENUM(BlueprintType)
enum class ETacEquipSlot : uint8
{
	Primary,
	Sidearm,
	Melee,
	Utility,
	Device,
	None
};

/** Upper-body animation family for a weapon. */
UENUM(BlueprintType)
enum class ETacWeaponStance : uint8
{
	Rifle,
	Pistol,
	Throwable,
	Device,
	Melee
};

/** State of the Breach Core as known to every player. */
UENUM(BlueprintType)
enum class ETacCoreState : uint8
{
	/** Carried by an attacker, or no round in progress. */
	Inactive,
	Dropped,
	Seated,
	Purged,
	Detonated
};

/** Outcome of a purchase request. */
UENUM(BlueprintType)
enum class ETacPurchaseResult : uint8
{
	Success,
	InvalidItem,
	NotAlive,
	BuyPhaseOver,
	OutsideBuyZone,
	WrongSide,
	CannotCarry,
	InsufficientFunds
};

/** Physical surfaces. Values match the PhysicalSurfaces list in DefaultEngine.ini. */
namespace TacSurface
{
	constexpr EPhysicalSurface Default = SurfaceType_Default;
	constexpr EPhysicalSurface Concrete = SurfaceType1;
	constexpr EPhysicalSurface SolidMetal = SurfaceType2;
	constexpr EPhysicalSurface SheetMetal = SurfaceType3;
	constexpr EPhysicalSurface Wood = SurfaceType4;
	constexpr EPhysicalSurface Glass = SurfaceType5;
	constexpr EPhysicalSurface Dirt = SurfaceType6;
	constexpr EPhysicalSurface Water = SurfaceType7;
	constexpr EPhysicalSurface Flesh = SurfaceType8;
	constexpr EPhysicalSurface Rubber = SurfaceType9;
	constexpr EPhysicalSurface Grate = SurfaceType10;
}

/** Custom collision channels. Values match DefaultChannelResponses in DefaultEngine.ini. */
namespace TacCollision
{
	/** Object type of thrown utility (the template project already reserved channel 1 for projectiles). */
	constexpr ECollisionChannel Projectile = ECC_GameTraceChannel1;

	/** Bullet traces against the world. Characters ignore it: they are resolved with rewound hitboxes instead. */
	constexpr ECollisionChannel Weapon = ECC_GameTraceChannel2;

	/** "Use" traces for interactables. */
	constexpr ECollisionChannel Interact = ECC_GameTraceChannel3;
}

/** Helpers shared by gameplay and UI. */
namespace Tac
{
	FORCEINLINE ETacTeam OtherTeam(ETacTeam Team)
	{
		return Team == ETacTeam::One ? ETacTeam::Two : (Team == ETacTeam::Two ? ETacTeam::One : ETacTeam::None);
	}

	FORCEINLINE ETacSide OtherSide(ETacSide Side)
	{
		return Side == ETacSide::Attack ? ETacSide::Defense : (Side == ETacSide::Defense ? ETacSide::Attack : ETacSide::None);
	}

	/** True for the two teams that actually play. */
	FORCEINLINE bool IsPlayingTeam(ETacTeam Team)
	{
		return Team == ETacTeam::One || Team == ETacTeam::Two;
	}

	/** Index into per-team arrays. Only valid for playing teams. */
	FORCEINLINE int32 TeamIndex(ETacTeam Team)
	{
		check(IsPlayingTeam(Team));
		return Team == ETacTeam::One ? 0 : 1;
	}

	FORCEINLINE ETacTeam TeamFromIndex(int32 Index)
	{
		return Index == 0 ? ETacTeam::One : ETacTeam::Two;
	}

	/** Phases in which players can deal damage and interact with objectives. */
	FORCEINLINE bool IsRoundActive(ETacMatchPhase Phase)
	{
		return Phase == ETacMatchPhase::Live || Phase == ETacMatchPhase::Breach;
	}

	/** Phases in which weapons may be fired at all. */
	FORCEINLINE bool IsCombatAllowed(ETacMatchPhase Phase)
	{
		return IsRoundActive(Phase) || Phase == ETacMatchPhase::Warmup || Phase == ETacMatchPhase::Debrief
			|| Phase == ETacMatchPhase::WaitingForPlayers;
	}

	/** Phases in which characters are rooted in place. */
	FORCEINLINE bool IsMovementLocked(ETacMatchPhase Phase)
	{
		return Phase == ETacMatchPhase::Staging || Phase == ETacMatchPhase::Halftime || Phase == ETacMatchPhase::MatchOver;
	}
}
