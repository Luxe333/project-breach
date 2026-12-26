#include "Character/TacTrainingDummy.h"

#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "Movement/TacCharacterMovement.h"
#include "TimerManager.h"

ATacTrainingDummy::ATacTrainingDummy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bUseControllerRotationYaw = false;
}

void ATacTrainingDummy::BeginPlay()
{
	if (HasAuthority())
	{
		// No team: every player can shoot it without triggering friendly-fire rules.
		InitializeTeam(ETacTeam::None, FactionLook);
	}
	Super::BeginPlay();
	Home = GetActorLocation();
	if (HasAuthority())
	{
		// A body without a controller starts with its movement switched off.
		GetTacMovement()->bRunPhysicsWithNoController = true;
		GetTacMovement()->SetDefaultMovementMode();
		if (bWearsArmor)
		{
			GetHealth()->GiveArmor(true);
		}
	}
}

void ATacTrainingDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && PatrolDistance > 0.f && IsAlive())
	{
		const FVector Axis = GetActorRightVector();
		const double Along = (GetActorLocation() - Home) | Axis;
		if (Along > PatrolDistance * 0.5f)
		{
			PatrolDirection = -1.f;
		}
		else if (Along < -PatrolDistance * 0.5f)
		{
			PatrolDirection = 1.f;
		}
		AddMovementInput(Axis, PatrolDirection);
	}
}

FTacDamageResult ATacTrainingDummy::ReceiveDamage(const FTacDamageInfo& Info, const FVector& HitPoint)
{
	const FTacDamageResult Result = Super::ReceiveDamage(Info, HitPoint);
#if ENABLE_DRAW_DEBUG
	if (Result.HealthLost > 0.f && GetNetMode() != NM_DedicatedServer)
	{
		const FColor Color = Info.Region == ETacHitRegion::Head ? FColor(255, 140, 40) : FColor(120, 235, 220);
		DrawDebugString(GetWorld(), HitPoint + FVector(0., 0., 12.), FString::Printf(TEXT("%.0f"), Result.HealthLost), nullptr, Color, 0.9f, true, 1.4f);
	}
#endif
	UE_LOG(LogTacWeapon, Log, TEXT("Dummy hit: region %d, %.0f health, %.0f armour%s"), static_cast<int32>(Info.Region), Result.HealthLost, Result.ArmorLost,
		Result.bKilled ? TEXT(", eliminated") : TEXT(""));
	return Result;
}

void ATacTrainingDummy::Die(const FTacDamageInfo& Info)
{
	Super::Die(Info);
	GetWorldTimerManager().SetTimer(ReviveTimer, this, &ATacTrainingDummy::StandUp, ReviveDelay, false);
}

void ATacTrainingDummy::StandUp()
{
	SetActorLocation(Home, false, nullptr, ETeleportType::TeleportPhysics);
	Revive();
	if (bWearsArmor)
	{
		GetHealth()->GiveArmor(true);
	}
}
