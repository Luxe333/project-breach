#include "AI/TacBotController.h"

#include "AI/TacBotManager.h"
#include "Character/TacCharacter.h"
#include "Character/TacHealthComponent.h"
#include "Character/TacHitboxComponent.h"
#include "Character/TacInteraction.h"
#include "Character/TacInventoryComponent.h"
#include "CollisionQueryParams.h"
#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Economy/TacEconomy.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Equipment/TacSmokeVolume.h"
#include "Equipment/TacThrowable.h"
#include "Equipment/TacThrownProjectile.h"
#include "FPSgame.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Movement/TacCharacterMovement.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "Objectives/TacBreachCore.h"
#include "Objectives/TacObjectiveSite.h"
#include "Weapons/TacFirearm.h"

#include <algorithm>

namespace
{
	constexpr double SenseInterval = 0.1;
	constexpr double ThinkInterval = 0.25;
	constexpr double SightRange = 9000.0;
	const double SightConeCos = FMath::Cos(FMath::DegreesToRadians(62.0));
	constexpr double SurpriseRange = 220.0;		// Bumping into somebody is noticed without looking.
	constexpr double TargetMemory = 2.5;
	constexpr double MinThrowDistance = 900.0;
	constexpr double MaxThrowDistance = 2600.0;
	constexpr double ChokeReach = 1000.0;		// Noise this close to a narrow passage is taken as coming through it.
	constexpr double UtilityInterval = 1.5;

	/** Pitch that hits a target with a fixed launch speed (flat trajectory). Returns false if out of range. */
	bool SolveThrowPitch(double Speed, double Gravity, double Horizontal, double Vertical, double& OutPitchDegrees)
	{
		const double SpeedSq = Speed * Speed;
		const double Root = SpeedSq * SpeedSq - Gravity * (Gravity * Horizontal * Horizontal + 2.0 * Vertical * SpeedSq);
		if (Root < 0.0 || Horizontal < 1.0)
		{
			return false;
		}
		OutPitchDegrees = FMath::RadiansToDegrees(FMath::Atan2(SpeedSq - FMath::Sqrt(Root), Gravity * Horizontal));
		return true;
	}
}

ATacBotController::ATacBotController()
{
	PrimaryActorTick.bCanEverTick = true;
	bWantsPlayerState = true;
	bSetControlRotationFromPawnOrientation = false;
	bAttachToPawn = true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Plumbing
// ---------------------------------------------------------------------------------------------------------------------

ATacCharacter* ATacBotController::GetBotCharacter() const
{
	return Cast<ATacCharacter>(GetPawn());
}

UTacBotManager* ATacBotController::GetManager() const
{
	const ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	return GameMode ? GameMode->GetBots() : nullptr;
}

double ATacBotController::GetNow() const
{
	return GetWorld()->GetTimeSeconds();
}

bool ATacBotController::IsDeployed() const
{
	const ATacCharacter* Self = GetBotCharacter();
	return Self && Self->IsAlive();
}

void ATacBotController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	Task = ETask::Idle;
	Target = nullptr;
	bTargetVisible = false;
	TargetLastSeen = -100.0;
	bTriggerDown = false;
	BurstLeft = 0;
	ThrowItem = nullptr;
	BlindUntil = 0.0;
	AlertUntil = 0.0;
	AimRotation = InPawn->GetActorRotation();
	NextThink = GetNow() + FMath::FRandRange(0.0, ThinkInterval);
	NextSense = GetNow() + FMath::FRandRange(0.0, SenseInterval);
	LastProgressLocation = InPawn->GetActorLocation();
	LastProgressTime = GetNow();

	if (const ATacCharacter* Self = GetBotCharacter())
	{
		// Steer with acceleration like a player does, so bots obey the same inertia and accuracy penalties.
		if (FNavMovementProperties* Properties = Self->GetCharacterMovement()->GetNavMovementProperties())
		{
			Properties->bUseAccelerationForPaths = true;
		}
	}
}

void ATacBotController::SetAssignedSite(ATacObjectiveSite* Site)
{
	AssignedSite = Site;
	HoldPoint = nullptr;
}

void ATacBotController::OnRoundPrepared()
{
	HoldPoint = nullptr;
	RoutePoint = nullptr;
	bRouteDone = false;
	NextUtilityTime = 0.0;
	LurkUntil = 0.f;
	if (IsDeployed())
	{
		BuyEquipment();
	}
}

void ATacBotController::Lurk(ATacObjectiveSite& Site, float UntilTimeRemaining)
{
	SetAssignedSite(&Site);
	LurkUntil = UntilTimeRemaining;
}

void ATacBotController::OnRoundLive()
{
	const ATacCharacter* Self = GetBotCharacter();
	UTacBotManager* Manager = GetManager();
	if (Self && Manager && AssignedSite.IsValid() && Self->GetSide() == ETacSide::Attack)
	{
		RoutePoint = Manager->ClaimPoint(ETacPointRole::Route, AssignedSite->GetSiteId(), *this);
		bRouteDone = !RoutePoint.IsValid();
	}
}

void ATacBotController::OnCoreSeated()
{
	bRouteDone = true;
	LurkUntil = 0.f;
	HoldPoint = nullptr;
	if (Task == ETask::Hold || Task == ETask::Travel)
	{
		Task = ETask::Idle;
		StopMovement();
	}
}

void ATacBotController::HearNoise(const FVector& Location, bool bFromTeam)
{
	if (bTargetVisible || !IsDeployed())
	{
		return;
	}
	const FVector Error(FMath::FRandRange(-120.f, 120.f), FMath::FRandRange(-120.f, 120.f), 0.f);
	TargetLastLocation = Location + Error;
	const double Distance = FVector::Dist(GetPawn()->GetActorLocation(), Location);
	// Far away information is worth knowing but not worth staring at.
	if (Distance < (bFromTeam ? 2500.0 : 3500.0))
	{
		AlertUntil = FMath::Max(AlertUntil, GetNow() + 2.0);
	}
}

bool ATacBotController::ShouldFaceNoise() const
{
	// Turning towards every noise behind a wall would give away the angle that is being held for the team. Only
	// somebody close by, or roughly where the bot is looking anyway, is worth it.
	if (Task != ETask::Hold || !bHasLookPoint)
	{
		return true;
	}
	const FVector Location = GetPawn()->GetActorLocation();
	const FVector ToNoise = TargetLastLocation - Location;
	return ToNoise.SizeSquared() < FMath::Square(800.0) || (ToNoise.GetSafeNormal2D() | (LookPoint - Location).GetSafeNormal2D()) > 0.8;
}

void ATacBotController::ConsiderRotation(ATacObjectiveSite& Site)
{
	if (AssignedSite.Get() != &Site && FMath::FRand() < 0.55f)
	{
		SetAssignedSite(&Site);
		Task = ETask::Idle;
	}
}

void ATacBotController::Blind(float Duration)
{
	BlindUntil = FMath::Max(BlindUntil, GetNow() + Duration);
	bTargetVisible = false;
	ReleaseTrigger();
}

// ---------------------------------------------------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------------------------------------------------

void ATacBotController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const ATacGameState* State = GetWorld()->GetGameState<ATacGameState>();
	if (!IsDeployed() || !State)
	{
		return;
	}

	const double Now = GetNow();
	if (Now >= NextSense)
	{
		NextSense = Now + SenseInterval;
		UpdateSenses();
	}
	if (Now >= NextThink && !Tac::IsMovementLocked(State->GetPhase()))
	{
		NextThink = Now + ThinkInterval;
		Think();
		UnstickIfNeeded();
	}
	UpdateThrow();
	UpdateCombat(DeltaSeconds);
	UpdateGait();
}

void ATacBotController::UpdateControlRotation(float DeltaTime, bool bUpdatePawn)
{
	SetControlRotation(AimRotation);
	if (APawn* ControlledPawn = GetPawn(); ControlledPawn && bUpdatePawn)
	{
		ControlledPawn->FaceRotation(AimRotation, DeltaTime);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Senses
// ---------------------------------------------------------------------------------------------------------------------

bool ATacBotController::CanSee(const ATacCharacter& Other) const
{
	const ATacCharacter* Self = GetBotCharacter();
	const FVector Eye = Self->GetShotOrigin();
	const FVector OtherEye = Other.GetShotOrigin();
	const FVector ToOther = OtherEye - Eye;
	const double Distance = ToOther.Size();
	if (Distance > SightRange || (Distance > SurpriseRange && (ToOther.GetSafeNormal() | AimRotation.Vector()) < SightConeCos))
	{
		return false;
	}

	const UTacSmokeSubsystem* Smoke = GetWorld()->GetSubsystem<UTacSmokeSubsystem>();
	const FCollisionQueryParams Params(SCENE_QUERY_STAT(TacBotSight), false, Self);
	for (const FVector& Point : { OtherEye, Other.GetActorLocation() })
	{
		FHitResult Hit;
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Point, TacCollision::Weapon, Params) && !(Smoke && Smoke->IsSegmentObscured(Eye, Point)))
		{
			return true;
		}
	}
	return false;
}

void ATacBotController::UpdateSenses()
{
	const ATacCharacter* Self = GetBotCharacter();
	const double Now = GetNow();
	if (Now < BlindUntil)
	{
		return;
	}

	ATacCharacter* Best = nullptr;
	double BestScore = TNumericLimits<double>::Max();
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		ATacCharacter* Other = *It;
		if (!Other->IsAlive() || Self->IsFriendly(Other) || !CanSee(*Other))
		{
			continue;
		}
		if (UTacBotManager* Manager = GetManager())
		{
			Manager->NoteContact(Self->GetTeam(), *Other);
		}
		// Closest first, but stay on the current target unless another one is clearly more urgent.
		double Score = FVector::Dist(Self->GetActorLocation(), Other->GetActorLocation());
		Score *= Other == Target ? 0.6 : 1.0;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Other;
		}
	}

	if (!Best)
	{
		bTargetVisible = false;
		return;
	}

	const bool bNewContact = Best != Target || Now - TargetLastSeen > 1.0;
	if (bNewContact)
	{
		TargetFirstSeen = Now;
		bHeldAngle = Task == ETask::Hold && Self->GetVelocity().SizeSquared2D() < FMath::Square(40.0);
		const float ErrorAngle = FMath::FRandRange(0.f, UE_TWO_PI);
		AimErrorDirection = FVector2D(FMath::Cos(ErrorAngle), FMath::Sin(ErrorAngle));
		const UTacBotManager* Manager = GetManager();
		bAimForHead = Manager && FMath::FRand() < Manager->GetSkill().HeadshotChance;
		if (UTacBotManager* MutableManager = GetManager())
		{
			MutableManager->ReportSighting(Self->GetTeam(), *Best);
		}
	}
	Target = Best;
	bTargetVisible = true;
	TargetLastSeen = Now;
	TargetLastLocation = Best->GetActorLocation();
}

bool ATacBotController::HasTarget() const
{
	return Target.IsValid() && Target->IsAlive() && (bTargetVisible || GetNow() - TargetLastSeen < TargetMemory);
}

// ---------------------------------------------------------------------------------------------------------------------
// Decisions
// ---------------------------------------------------------------------------------------------------------------------

ATacBreachCore* ATacBotController::FindCore() const
{
	TActorIterator<ATacBreachCore> It(GetWorld());
	return It ? *It : nullptr;
}

bool ATacBotController::IsClosestTeammateTo(const FVector& Location) const
{
	const ATacCharacter* Self = GetBotCharacter();
	const double OwnDistance = FVector::DistSquared(Self->GetActorLocation(), Location);
	for (const ATacBotController* Other : GetManager()->GetBots(Self->GetTeam()))
	{
		if (Other != this && Other->IsDeployed() && FVector::DistSquared(Other->GetPawn()->GetActorLocation(), Location) < OwnDistance)
		{
			return false;
		}
	}
	return true;
}

void ATacBotController::TravelTo(const FVector& Location, float AcceptRadius)
{
	const bool bSameGoal = Task == ETask::Travel && FVector::DistSquared(Destination, Location) < FMath::Square(60.0);
	if (bSameGoal && GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		return;
	}
	Task = ETask::Travel;
	Destination = Location;
	DestinationRadius = AcceptRadius;
	MoveToLocation(Location, AcceptRadius, false, true, true, true);
}

void ATacBotController::HoldAt(const ATacTacticalPoint* Point)
{
	StopMovement();
	Task = ETask::Hold;
	bHasLookPoint = Point != nullptr;
	if (Point)
	{
		LookPoint = Point->GetActorLocation() + Point->GetActorForwardVector() * 1500.0;
	}
}

void ATacBotController::Think()
{
	const ATacCharacter* Self = GetBotCharacter();
	if (!GetManager() || Self->GetInteraction()->IsInteracting())
	{
		// Drop what you are doing if somebody shows up, unless it is nearly finished.
		if (bTargetVisible && Self->GetInteraction()->GetProgress() < 0.6f)
		{
			Self->GetInteraction()->CancelInteraction();
			Task = ETask::Idle;
		}
		return;
	}

	// Fighting takes priority over walking somewhere.
	const double Distance = FVector::Dist(Self->GetActorLocation(), TargetLastLocation);
	if (HasTarget() && bTargetVisible && Distance > 450.0)
	{
		if (GetMoveStatus() == EPathFollowingStatus::Moving)
		{
			StopMovement();
			Task = ETask::Idle;
		}
		return;
	}

	if (!AssignedSite.IsValid())
	{
		// No objectives on this map: hunt whatever was seen or heard last.
		if (GetNow() < AlertUntil)
		{
			TravelTo(TargetLastLocation, 200.f);
		}
		else if (GetMoveStatus() != EPathFollowingStatus::Moving)
		{
			FNavLocation Random;
			const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			if (Navigation && Navigation->GetRandomReachablePointInRadius(Self->GetActorLocation(), 2500.f, Random))
			{
				Task = ETask::Idle;
				TravelTo(Random.Location);
			}
		}
		return;
	}

	if (Self->GetSide() == ETacSide::Attack)
	{
		ThinkAttack();
	}
	else
	{
		ThinkDefense();
	}
}

void ATacBotController::ThinkAttack()
{
	ATacCharacter* Self = GetBotCharacter();
	UTacBotManager* Manager = GetManager();
	const ATacGameState* State = GetWorld()->GetGameState<ATacGameState>();
	const FVector Location = Self->GetActorLocation();
	const bool bHasCore = Self->GetInventory()->FindInSlot(ETacEquipSlot::Device) != nullptr;
	ATacBreachCore* Core = FindCore();

	if (State->GetPhase() == ETacMatchPhase::Breach)
	{
		// The Core is down: keep defenders away from it.
		if (!HoldPoint.IsValid())
		{
			HoldPoint = Manager->ClaimPoint(ETacPointRole::Guard, AssignedSite->GetSiteId(), *this);
		}
		const FVector Goal = HoldPoint.IsValid() ? HoldPoint->GetActorLocation() : AssignedSite->GetActorLocation();
		if (FVector::Dist2D(Location, Goal) > 130.0)
		{
			TravelTo(Goal);
		}
		else if (Task != ETask::Hold)
		{
			HoldAt(HoldPoint.Get());
			if (!HoldPoint.IsValid() && Core)
			{
				LookPoint = Core->GetActorLocation();
				bHasLookPoint = true;
			}
		}
		return;
	}

	// A dropped Core is everyone's problem, but one volunteer is enough.
	if (Core && Core->GetState() == ETacCoreState::Dropped && IsClosestTeammateTo(Core->GetActorLocation()))
	{
		TravelTo(Core->GetActorLocation(), 20.f);
		return;
	}

	// Lurkers stop short of their site, make themselves known and join the others later.
	if (LurkUntil > 0.f && State->GetPhaseTimeRemaining() < LurkUntil)
	{
		LurkUntil = 0.f;
		SetAssignedSite(Manager->GetAttackTarget());
		RoutePoint = Manager->ClaimPoint(ETacPointRole::Route, AssignedSite->GetSiteId(), *this);
		bRouteDone = !RoutePoint.IsValid();
		Task = ETask::Idle;
	}
	if (LurkUntil > 0.f && RoutePoint.IsValid() && FVector::Dist2D(Location, RoutePoint->GetActorLocation()) < 220.0)
	{
		if (Task != ETask::Hold)
		{
			HoldAt(RoutePoint.Get());
			LookPoint = AssignedSite->GetActorLocation();
		}
		return;
	}

	const bool bHurry = State->GetPhaseTimeRemaining() < 40.f;
	if (!bRouteDone && !bHurry)
	{
		if (RoutePoint.IsValid() && FVector::Dist2D(Location, RoutePoint->GetActorLocation()) > 220.0)
		{
			TravelTo(RoutePoint->GetActorLocation(), 120.f);
			return;
		}
		bRouteDone = true;
	}

	const double SiteDistance = FVector::Dist2D(Location, AssignedSite->GetActorLocation());
	if (GetNow() >= NextUtilityTime && SiteDistance < 3000.0 && SiteDistance > MinThrowDistance && ThrowOnSite())
	{
		return;
	}

	if (bHasCore && AssignedSite->Contains(Location))
	{
		if (!bTargetVisible && Self->GetInteraction()->StartInteractionWith(AssignedSite.Get()))
		{
			StopMovement();
			Task = ETask::SeatCore;
		}
		return;
	}

	// Everybody else enters the site with the carrier and spreads out around it.
	if (bHasCore)
	{
		if (Task != ETask::Travel || !AssignedSite->Contains(Destination))
		{
			TravelTo(AssignedSite->GetRandomPoint(), 60.f);
		}
		else
		{
			TravelTo(Destination, 60.f);
		}
		return;
	}
	if (!HoldPoint.IsValid())
	{
		HoldPoint = Manager->ClaimPoint(ETacPointRole::Guard, AssignedSite->GetSiteId(), *this);
	}
	const FVector Goal = HoldPoint.IsValid() ? HoldPoint->GetActorLocation() : AssignedSite->GetActorLocation();
	if (FVector::Dist2D(Location, Goal) > 130.0)
	{
		TravelTo(Goal);
	}
	else if (Task != ETask::Hold)
	{
		HoldAt(HoldPoint.Get());
	}
}

void ATacBotController::ThinkDefense()
{
	ATacCharacter* Self = GetBotCharacter();
	UTacBotManager* Manager = GetManager();
	const ATacGameState* State = GetWorld()->GetGameState<ATacGameState>();
	const FVector Location = Self->GetActorLocation();

	if (State->GetPhase() == ETacMatchPhase::Breach)
	{
		ATacBreachCore* Core = FindCore();
		if (!Core || Core->GetState() != ETacCoreState::Seated)
		{
			return;
		}
		const float TimeLeft = State->GetPhaseTimeRemaining();
		const bool bCanMakeIt = TimeLeft > Core->GetInteractDuration(*Self) + 0.5f;
		if (!bCanMakeIt && FVector::Dist(Location, Core->GetActorLocation()) < 2200.0)
		{
			// Too late to purge. Save the equipment instead of dying to the blast.
			FNavLocation Away;
			const UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
			if (Navigation && GetMoveStatus() != EPathFollowingStatus::Moving)
			{
				const FVector Direction = (Location - Core->GetActorLocation()).GetSafeNormal2D();
				if (Navigation->ProjectPointToNavigation(Location + Direction * 1800.0, Away, FVector(900.)))
				{
					Task = ETask::Idle;
					TravelTo(Away.Location, 150.f);
				}
			}
			return;
		}

		if (Core->CanInteract(*Self) && !bTargetVisible)
		{
			if (Self->GetInteraction()->StartInteractionWith(Core))
			{
				StopMovement();
				Task = ETask::PurgeCore;
				return;
			}
		}
		TravelTo(Core->GetActorLocation(), 45.f);
		return;
	}

	// Deny the approach that is making noise, at its narrowest place if the noise comes from one.
	if (GetNow() >= NextUtilityTime && GetNow() < AlertUntil)
	{
		const ATacTacticalPoint* Choke = Manager->FindNearestPoint(ETacPointRole::Choke, AssignedSite->GetSiteId(), TargetLastLocation, ChokeReach);
		if (Choke && ThrowToDeny(Choke->GetActorLocation()))
		{
			UE_LOG(LogTacBot, Verbose, TEXT("%s denies choke point %s"), *GetNameSafe(PlayerState), *Choke->GetName());
			return;
		}
		if (ThrowToDeny(TargetLastLocation))
		{
			return;
		}
	}

	if (!HoldPoint.IsValid())
	{
		HoldPoint = Manager->ClaimPoint(ETacPointRole::Hold, AssignedSite->GetSiteId(), *this);
	}
	const FVector Goal = HoldPoint.IsValid() ? HoldPoint->GetActorLocation() : AssignedSite->GetActorLocation();
	if (FVector::Dist2D(Location, Goal) > 110.0)
	{
		TravelTo(Goal, 50.f);
	}
	else if (Task != ETask::Hold)
	{
		HoldAt(HoldPoint.Get());
	}
}

void ATacBotController::UpdateGait()
{
	ATacCharacter* Self = GetBotCharacter();
	const ATacGameState* State = GetWorld()->GetGameState<ATacGameState>();
	const bool bMoving = GetMoveStatus() == EPathFollowingStatus::Moving;
	const bool bCalm = !HasTarget() && GetNow() > AlertUntil;

	bool bSprint = false;
	bool bWalk = false;
	if (bMoving && bCalm)
	{
		const double SiteDistance = AssignedSite.IsValid() ? FVector::Dist2D(Self->GetActorLocation(), AssignedSite->GetActorLocation()) : 0.0;
		const bool bUrgent = State->GetPhase() == ETacMatchPhase::Breach;
		bSprint = SiteDistance > 3800.0 || (bUrgent && Self->GetSide() == ETacSide::Defense && SiteDistance > 1800.0);
		bWalk = !bUrgent && Self->GetSide() == ETacSide::Attack && SiteDistance < 2200.0 && SiteDistance > 1100.0
			&& State->GetPhaseTimeRemaining() > 55.f;
	}
	Self->SetSprintHeld(bSprint);
	Self->SetWalkHeld(bWalk);
}

void ATacBotController::UnstickIfNeeded()
{
	const double Now = GetNow();
	const FVector Location = GetPawn()->GetActorLocation();
	if (GetMoveStatus() != EPathFollowingStatus::Moving || FVector::DistSquared(Location, LastProgressLocation) > FMath::Square(60.0))
	{
		LastProgressLocation = Location;
		LastProgressTime = Now;
		return;
	}
	if (Now - LastProgressTime > 1.2)
	{
		// Blocked, usually by a team-mate in a doorway: hop and step aside, then plan a new path.
		LastProgressTime = Now;
		GetBotCharacter()->Jump();
		StrafeUntil = Now + 0.4;
		StrafeDirection = FMath::RandBool() ? 1.f : -1.f;
		StopMovement();
		Task = ETask::Idle;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Combat
// ---------------------------------------------------------------------------------------------------------------------

FVector ATacBotController::GetAimPoint(const ATacCharacter& TargetCharacter) const
{
	const FVector Head = TargetCharacter.GetShotOrigin() + FVector(0., 0., 4.);
	const FVector Chest = TargetCharacter.GetActorLocation() + FVector(0., 0., TargetCharacter.IsCrouched() ? 12. : 32.);
	return bAimForHead ? Head : Chest;
}

bool ATacBotController::IsLineOfFireClear(const FVector& TargetPoint) const
{
	const ATacCharacter* Self = GetBotCharacter();
	const UTacHitboxSubsystem* Hitboxes = GetWorld()->GetSubsystem<UTacHitboxSubsystem>();
	const FVector Start = Self->GetShotOrigin();
	const FVector Delta = TargetPoint - Start;
	const AActor* Ignored[] = { Self };
	FTacHitboxHit Hit;
	if (Hitboxes && Hitboxes->Raycast(-1.0, Start, Delta.GetSafeNormal(), static_cast<float>(Delta.Size()), Ignored, Hit))
	{
		return !Self->IsFriendly(Cast<ATacCharacter>(Hit.Actor.Get()));
	}
	return true;
}

void ATacBotController::ReleaseTrigger()
{
	if (bTriggerDown)
	{
		bTriggerDown = false;
		if (const ATacCharacter* Self = GetBotCharacter())
		{
			if (ATacWeapon* Weapon = Self->GetInventory()->GetActiveWeapon())
			{
				Weapon->StopFire();
			}
		}
	}
}

void ATacBotController::SelectWeapon()
{
	UTacInventoryComponent* Inventory = GetBotCharacter()->GetInventory();
	ATacFirearm* Primary = Cast<ATacFirearm>(Inventory->FindInSlot(ETacEquipSlot::Primary));
	ATacFirearm* Sidearm = Cast<ATacFirearm>(Inventory->FindInSlot(ETacEquipSlot::Sidearm));

	ATacFirearm* Wanted = Primary ? Primary : Sidearm;
	if (Primary && Sidearm && Primary->GetMagazineAmmo() == 0 && Sidearm->GetMagazineAmmo() > 0
		&& (Primary->GetReserveAmmo() == 0 || (bTargetVisible && !Primary->IsReloading())))
	{
		Wanted = Sidearm;	// Faster than reloading in somebody's face.
	}
	if (Wanted && Inventory->GetActiveWeapon() != Wanted)
	{
		ReleaseTrigger();
		Inventory->EquipWeapon(Wanted);
	}
}

void ATacBotController::UpdateCombat(float DeltaSeconds)
{
	ATacCharacter* Self = GetBotCharacter();
	const UTacBotManager* Manager = GetManager();
	if (!Manager)
	{
		return;
	}
	const FTacBotSkill& Skill = Manager->GetSkill();
	const double Now = GetNow();
	const FVector Eye = Self->GetShotOrigin();
	const bool bThrowing = ThrowItem.IsValid();
	const bool bInteracting = Self->GetInteraction()->IsInteracting();
	// Whoever waits with the sights on a doorway is faster and more precise than whoever comes through it.
	const float Readiness = bHeldAngle ? Skill.HeldAngleFactor : 1.f;
	const double ReactionTime = Skill.ReactionTime * Readiness;
	const bool bReacted = HasTarget() && Now - TargetFirstSeen > ReactionTime;

	if (!bThrowing && !bInteracting)
	{
		SelectWeapon();
	}
	ATacFirearm* Firearm = Cast<ATacFirearm>(Self->GetInventory()->GetActiveWeapon());
	const FTacSprayState Spray = Firearm ? Firearm->GetCurrentSpray() : FTacSprayState();

	// Where to look.
	FRotator Desired = AimRotation;
	float TurnRate = Skill.AimSpeed;
	if (bThrowing)
	{
		Desired = ThrowAim;
		TurnRate = 500.f;
	}
	else if (bReacted && Target.IsValid())
	{
		const FVector AimPoint = bTargetVisible ? GetAimPoint(*Target) : TargetLastLocation + FVector(0., 0., 40.);
		Desired = (AimPoint - Eye).Rotation();

		// The initial error is worked off while tracking, like a player settling on the target.
		const double Tracking = Now - TargetFirstSeen - ReactionTime;
		const double Error = Skill.AimError * Readiness * FMath::Exp(-Tracking * 2.4) + Skill.AimError * 0.09;
		Desired.Yaw += AimErrorDirection.X * Error - Spray.Offset.X * Skill.RecoilControl;
		Desired.Pitch += AimErrorDirection.Y * Error * 0.6 - Spray.Offset.Y * Skill.RecoilControl;
	}
	else if (Now < AlertUntil && ShouldFaceNoise())
	{
		Desired = (TargetLastLocation + FVector(0., 0., 40.) - Eye).Rotation();
	}
	else if (Task == ETask::Hold && bHasLookPoint)
	{
		if (Now >= NextGlance)
		{
			NextGlance = Now + FMath::FRandRange(1.5, 4.0);
			GlanceYaw = FMath::FRandRange(-22.f, 22.f);
		}
		Desired = (LookPoint - Eye).Rotation() + FRotator(0., GlanceYaw, 0.);
		Desired.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Desired.Pitch), -12.0, 12.0);
		TurnRate = 110.f;
	}
	else if (Self->GetVelocity().SizeSquared2D() > FMath::Square(60.0))
	{
		Desired = FRotator(0.0, Self->GetVelocity().Rotation().Yaw, 0.0);
		TurnRate = 300.f;
	}

	if (Now >= BlindUntil)
	{
		const FRotator Delta = (Desired - AimRotation).GetNormalized();
		const double Magnitude = FMath::Max(FMath::Abs(Delta.Yaw), FMath::Abs(Delta.Pitch));
		// Ease in on the target instead of snapping to it with constant speed.
		const double Step = FMath::Min(TurnRate, 40.0 + Magnitude * 9.0) * DeltaSeconds;
		AimRotation = (AimRotation + Delta * FMath::Min(1.0, Step / FMath::Max(Magnitude, 0.01))).GetNormalized();
		AimRotation.Roll = 0.0;
	}

	// Short side steps, between bursts and to get out of jams.
	if (Now < StrafeUntil && !bInteracting)
	{
		Self->AddMovementInput(FRotationMatrix(FRotator(0., AimRotation.Yaw, 0.)).GetUnitAxis(EAxis::Y), StrafeDirection);
	}

	if (bThrowing || bInteracting || !Firearm)
	{
		ReleaseTrigger();
		return;
	}

	const UTacFirearmDefinition* Definition = Firearm->GetFirearm();
	if (!bReacted || !bTargetVisible || !Target.IsValid() || !Definition || Now < BlindUntil)
	{
		ReleaseTrigger();
		Self->SetCrouchHeld(false);
		// Use quiet moments to top up.
		if (Now - TargetLastSeen > 1.5 && Firearm->GetMagazineAmmo() < Definition->Ammo.MagazineSize * 0.6f)
		{
			Firearm->RequestReload();
		}
		if (Firearm->GetZoomFactor() > 1.f && Now - TargetLastSeen > 2.5 && Definition->Scope.bHasScope)
		{
			Firearm->StartAltFire();
		}
		return;
	}

	const FVector AimPoint = GetAimPoint(*Target);
	const double Distance = FVector::Dist(Eye, AimPoint);
	if (Definition->Scope.bHasScope && Firearm->GetZoomFactor() <= 1.f && Distance > 1300.0 && !Firearm->IsReloading())
	{
		Firearm->StartAltFire();
	}
	if (Firearm->GetMagazineAmmo() == 0)
	{
		ReleaseTrigger();
		Firearm->RequestReload();
		return;
	}

	// Count the rounds that actually left the barrel.
	if (bTriggerDown)
	{
		const uint32 Fired = Firearm->GetShotCounter() - LastShotCounter;
		LastShotCounter = Firearm->GetShotCounter();
		BurstLeft -= static_cast<int32>(Fired);
		const bool bSingle = Definition->Fire.Mode != ETacFireMode::Automatic;
		// A pull that released nothing (the weapon was busy, the round ended) must not keep the trigger down for ever.
		const bool bLost = Fired == 0 && (!Firearm->CanFire() || Now - TriggerTime > 0.6);
		if (BurstLeft <= 0 || bLost || (bSingle && Fired > 0))
		{
			ReleaseTrigger();
			const double Pause = bSingle ? Definition->Fire.GetShotInterval() + FMath::FRandRange(0.04, 0.16) : FMath::FRandRange(0.18, 0.42);
			NextBurstTime = Now + Pause;
			if (Distance > 600.0 && FMath::FRand() < 0.5f)
			{
				StrafeUntil = Now + FMath::FRandRange(0.15, 0.32);
				StrafeDirection = FMath::RandBool() ? 1.f : -1.f;
			}
		}
		return;
	}

	// Pull the trigger only when on target and standing well enough for the range.
	const double Tolerance = FMath::RadiansToDegrees(FMath::Atan2(bAimForHead ? 16.0 : 30.0, Distance)) + 0.35;
	const FRotator ToTarget = (AimPoint - Eye).Rotation();
	const FRotator Muzzle(AimRotation.Pitch + Spray.Offset.Y, AimRotation.Yaw + Spray.Offset.X, 0.0);
	const FRotator Off = (ToTarget - Muzzle).GetNormalized();
	const bool bOnTarget = FMath::Square(Off.Yaw) + FMath::Square(Off.Pitch) < FMath::Square(Tolerance);
	const bool bSteady = Distance < 500.0 || Self->GetVelocity().Size2D() < Self->GetTacMovement()->GetRunSpeed() * 0.35f;
	if (Now < NextBurstTime || Now < StrafeUntil || !Firearm->CanFire() || !bOnTarget || !bSteady || !IsLineOfFireClear(AimPoint))
	{
		return;
	}

	if (Definition->Fire.Mode == ETacFireMode::Automatic)
	{
		BurstLeft = Distance < 700.0 ? FMath::RandRange(6, 12) : (Distance < 2000.0 ? FMath::RandRange(3, 6) : FMath::RandRange(1, 3));
		Self->SetCrouchHeld(Distance > 1200.0 && FMath::FRand() < 0.35f);
	}
	else
	{
		BurstLeft = 1;
	}
	LastShotCounter = Firearm->GetShotCounter();
	TriggerTime = Now;
	bTriggerDown = true;
	Firearm->StartFire();
}

// ---------------------------------------------------------------------------------------------------------------------
// Utility
// ---------------------------------------------------------------------------------------------------------------------

bool ATacBotController::IsThrowDistance(const FVector& Spot) const
{
	const double Distance = FVector::Dist(GetPawn()->GetActorLocation(), Spot);
	return Distance > MinThrowDistance && Distance < MaxThrowDistance;
}

bool ATacBotController::IsTeammateNear(const FVector& Spot, double Radius) const
{
	const ATacCharacter* Self = GetBotCharacter();
	for (TActorIterator<ATacCharacter> It(GetWorld()); It; ++It)
	{
		if (It->IsAlive() && It->GetTeam() == Self->GetTeam() && FVector::DistSquared(It->GetActorLocation(), Spot) < FMath::Square(Radius))
		{
			return true;
		}
	}
	return false;
}

bool ATacBotController::ThrowOnSite()
{
	const FVector Site = AssignedSite->GetActorLocation();
	const ATacTacticalPoint* SmokePoint = GetManager()->FindRandomPoint(ETacPointRole::SmokeTarget, AssignedSite->GetSiteId());
	if ((SmokePoint && ThrowAt(ATacSmokeProjectile::StaticClass(), SmokePoint->GetActorLocation()))
		|| ThrowAt(ATacFlashProjectile::StaticClass(), Site + FVector(0., 0., 150.)))
	{
		return true;
	}
	// A frag is worth more where somebody was just noticed than in the middle of the site.
	const bool bKnowsBetter = GetNow() < AlertUntil && IsThrowDistance(TargetLastLocation);
	return ThrowAt(ATacFragProjectile::StaticClass(), bKnowsBetter ? TargetLastLocation - FVector(0., 0., 60.) : Site);
}

bool ATacBotController::ThrowToDeny(const FVector& Spot)
{
	if (!IsThrowDistance(Spot))
	{
		return false;
	}
	const FVector Ground = Spot - FVector(0., 0., 60.);
	return ThrowAt(ATacIncendiaryProjectile::StaticClass(), Ground) || ThrowAt(ATacFragProjectile::StaticClass(), Ground)
		|| ThrowAt(ATacFlashProjectile::StaticClass(), Ground + FVector(0., 0., 200.));
}

bool ATacBotController::ThrowAt(TSubclassOf<ATacThrownProjectile> Type, const FVector& Location)
{
	ATacCharacter* Self = GetBotCharacter();
	ATacThrowable* Item = nullptr;
	for (ATacWeapon* Weapon : Self->GetInventory()->GetWeapons())
	{
		ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
		if (Throwable && Throwable->GetThrowable() && Throwable->GetThrowable()->ProjectileClass && Throwable->GetThrowable()->ProjectileClass->IsChildOf(Type))
		{
			Item = Throwable;
			break;
		}
	}
	if (!Item || bTargetVisible || ThrowItem.IsValid())
	{
		return false;
	}
	const UTacThrowableDefinition* Definition = Item->GetThrowable();
	if (Definition->EffectDamage > 0.f && IsTeammateNear(Location, Definition->EffectRadius))
	{
		return false;
	}

	const FVector Eye = Self->GetShotOrigin();
	const FVector Delta = Location - Eye;
	double Pitch = 0.0;
	if (!SolveThrowPitch(Definition->ThrowSpeed, -GetWorld()->GetGravityZ(), Delta.Size2D(), Delta.Z, Pitch))
	{
		return false;
	}
	ReleaseTrigger();
	StopMovement();
	Task = ETask::Idle;
	ThrowItem = Item;
	ThrowAim = FRotator(Pitch - 7.0, Delta.Rotation().Yaw, 0.0);	// ComputeThrow adds the same loft back.
	ThrowTime = GetNow() + Definition->EquipTime + 0.35;
	NextUtilityTime = ThrowTime + UtilityInterval;
	UE_LOG(LogTacBot, Verbose, TEXT("%s throws %s"), *GetNameSafe(PlayerState), *GetNameSafe(Definition));
	Self->GetInventory()->EquipWeapon(Item);
	return true;
}

void ATacBotController::UpdateThrow()
{
	if (ThrowTime > 0.0 && GetNow() >= ThrowTime)
	{
		ThrowTime = 0.0;
		ATacThrowable* Item = ThrowItem.Get();
		ThrowItem = nullptr;
		if (Item && GetBotCharacter()->GetInventory()->GetActiveWeapon() == Item)
		{
			Item->ThrowTowards(ThrowAim, false);
		}
	}
	else if (ThrowItem.IsValid() && GetBotCharacter()->GetInventory()->GetActiveWeapon() != ThrowItem.Get())
	{
		ThrowItem = nullptr;
		ThrowTime = 0.0;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Economy
// ---------------------------------------------------------------------------------------------------------------------

bool ATacBotController::TryBuy(const UTacItemDefinition* Item)
{
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	return Item && GameMode && GameMode->GetEconomy()->Purchase(*GetPlayerState<ATacPlayerState>(), Item) == ETacPurchaseResult::Success;
}

bool ATacBotController::BuyFirearm(std::initializer_list<ETacItemCategory> Categories, int32 Budget)
{
	TArray<const UTacItemDefinition*> Options;
	int32 TotalPrice = 0;
	for (const UTacItemDefinition* Item : UTacContent::Get().GetCatalog().Items)
	{
		const bool bWanted = Cast<UTacFirearmDefinition>(Item) && Item->Price > 0 && Item->Price <= Budget && Item->IsAllowedForSide(GetBotCharacter()->GetSide())
			&& std::find(Categories.begin(), Categories.end(), Item->Category) != Categories.end();
		if (bWanted)
		{
			Options.Add(Item);
			TotalPrice += Item->Price;
		}
	}
	int32 Pick = TotalPrice > 0 ? FMath::RandRange(0, TotalPrice - 1) : 0;
	for (const UTacItemDefinition* Item : Options)
	{
		Pick -= Item->Price;
		if (Pick < 0)
		{
			return TryBuy(Item);
		}
	}
	return false;
}

bool ATacBotController::BuyGear(ETacGearType Type)
{
	for (const UTacItemDefinition* Item : UTacContent::Get().GetCatalog().Items)
	{
		const UTacGearDefinition* Gear = Cast<UTacGearDefinition>(Item);
		if (Gear && Gear->GearType == Type)
		{
			return TryBuy(Gear);
		}
	}
	return false;
}

bool ATacBotController::BuyUtility(TSubclassOf<ATacThrownProjectile> Type)
{
	for (const UTacItemDefinition* Item : UTacContent::Get().GetCatalog().Items)
	{
		const UTacThrowableDefinition* Throwable = Cast<UTacThrowableDefinition>(Item);
		if (Throwable && Throwable->ProjectileClass && Throwable->ProjectileClass->IsChildOf(Type))
		{
			return TryBuy(Throwable);
		}
	}
	return false;
}

void ATacBotController::BuyEquipment()
{
	const ATacCharacter* Self = GetBotCharacter();
	const ATacPlayerState* Player = GetPlayerState<ATacPlayerState>();
	const bool bDefender = Self->GetSide() == ETacSide::Defense;
	constexpr int32 ArmorReserve = 1000;

	// Spend on a weapon only what still leaves armour affordable. A poor round is saved rather than half bought.
	if (!Self->GetInventory()->FindInSlot(ETacEquipSlot::Primary))
	{
		const int32 Budget = Player->GetFunds() - ArmorReserve;
		if (Budget >= 4500 && FMath::FRand() < 0.2f)
		{
			BuyFirearm({ ETacItemCategory::Precision }, Budget);
		}
		else if (Budget >= 2700)
		{
			BuyFirearm({ ETacItemCategory::Rifle }, Budget);
		}
		else if (Budget >= 1100)
		{
			BuyFirearm({ ETacItemCategory::SMG, ETacItemCategory::Shotgun }, Budget);
		}
		else if (FMath::FRand() < 0.35f)
		{
			BuyFirearm({ ETacItemCategory::Sidearm }, Player->GetFunds());
		}
	}
	if (!BuyGear(ETacGearType::VestAndHelmet))
	{
		BuyGear(ETacGearType::Vest);
	}
	if (bDefender && FMath::FRand() < 0.6f)
	{
		BuyGear(ETacGearType::PurgeKit);
	}
	if (Player->GetFunds() > 300)
	{
		BuyUtility(bDefender ? ATacIncendiaryProjectile::StaticClass() : ATacSmokeProjectile::StaticClass());
		BuyUtility(FMath::RandBool() ? ATacFlashProjectile::StaticClass() : ATacFragProjectile::StaticClass());
	}
}
