#include "Character/TacCharacter.h"

#include "AI/TacBotController.h"
#include "AI/TacBotManager.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Character/TacAnimInstance.h"
#include "Character/TacFootstepComponent.h"
#include "Character/TacHitboxComponent.h"
#include "Character/TacInteraction.h"
#include "Character/TacInventoryComponent.h"
#include "Character/TacViewmodelComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Data/TacAnimationSet.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacMatchRules.h"
#include "Data/TacMovementConfig.h"
#include "Data/TacPresentationSet.h"
#include "Engine/LocalPlayer.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "FX/TacEffectsSubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Match/TacGameMode.h"
#include "Match/TacGameState.h"
#include "Match/TacPlayerState.h"
#include "Movement/TacCharacterMovement.h"
#include "Net/UnrealNetwork.h"
#include "Player/TacPlayerController.h"
#include "Settings/TacUserSettings.h"
#include "Weapons/TacFirearm.h"

ATacCharacter::ATacCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UTacCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;
	bAlwaysRelevant = true;		// Ten players on a compact map: sound and kill feed need everybody anyway.
	SetNetUpdateFrequency(100.f);
	SetMinNetUpdateFrequency(33.f);
	SetNetCullDistanceSquared(FMath::Square(30000.f));

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	AutoPossessAI = EAutoPossessAI::Disabled;

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(32.f, 90.f);
	Capsule->SetCollisionResponseToChannel(TacCollision::Weapon, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(TacCollision::Projectile, ECR_Overlap);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0., 0., -90.), FRotator(0., -90., 0.));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetOwnerNoSee(true);
	Body->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
	Body->SetAnimInstanceClass(UTacAnimInstance::StaticClass());
	// Hitboxes are read from the bones, on the server too, so the pose must always be evaluated.
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Body->bEnableUpdateRateOptimizations = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Capsule);
	Camera->bUsePawnControlRotation = false;
	Camera->bEnableFirstPersonFieldOfView = true;
	Camera->FirstPersonFieldOfView = 64.f;
	Camera->bEnableFirstPersonScale = true;
	Camera->FirstPersonScale = 0.5f;	// Renders the weapon closer to the eye, so it does not poke into walls.

	Arms = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Arms"));
	Arms->SetupAttachment(Camera);
	Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Arms->SetOnlyOwnerSee(true);
	Arms->SetCastShadow(false);
	Arms->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::FirstPerson;
	Arms->SetAnimInstanceClass(UTacAnimInstance::StaticClass());
	Arms->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Arms->SetCanEverAffectNavigation(false);

	Health = CreateDefaultSubobject<UTacHealthComponent>(TEXT("Health"));
	Inventory = CreateDefaultSubobject<UTacInventoryComponent>(TEXT("Inventory"));
	Interaction = CreateDefaultSubobject<UTacInteractionComponent>(TEXT("Interaction"));
	Hitboxes = CreateDefaultSubobject<UTacHitboxComponent>(TEXT("Hitboxes"));
	Viewmodel = CreateDefaultSubobject<UTacViewmodelComponent>(TEXT("Viewmodel"));
	Footsteps = CreateDefaultSubobject<UTacFootstepComponent>(TEXT("Footsteps"));
}

void ATacCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATacCharacter, Team);
	DOREPLIFETIME(ATacCharacter, Side);
	DOREPLIFETIME(ATacCharacter, Death);
	DOREPLIFETIME(ATacCharacter, VisibleGear);
}

// ---------------------------------------------------------------------------------------------------------------------
// Life cycle
// ---------------------------------------------------------------------------------------------------------------------

void ATacCharacter::InitializeTeam(ETacTeam InTeam, ETacSide InSide)
{
	Team = InTeam;
	Side = InSide;
}

void ATacCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	const UTacMovementConfig& Config = UTacContent::Get().GetMovement();
	GetCapsuleComponent()->SetCapsuleSize(Config.CapsuleRadius, Config.StandingHalfHeight);
	EyeHeight = Config.StandingEyeHeight;
	LastEyeZ = GetShotOrigin().Z;

	Hitboxes->SetMesh(GetMesh());
	GetTacMovement()->OnLandedWithSpeed.AddUObject(this, &ATacCharacter::HandleLanded);
	if (HasAuthority())
	{
		Inventory->OnChanged.AddUObject(this, &ATacCharacter::UpdateVisibleGear);
		Health->OnVitalsChanged.AddUObject(this, &ATacCharacter::UpdateVisibleGear);
	}
}

void ATacCharacter::BeginPlay()
{
	Super::BeginPlay();
	ApplyFaction();
	OnRep_VisibleGear();
	NotifyWeaponChanged();
	if (Death.bDead)
	{
		OnRep_Death();
	}
}

void ATacCharacter::OnRep_Identity()
{
	if (HasActorBegunPlay())
	{
		ApplyFaction();
	}
}

void ATacCharacter::ApplyFaction()
{
	if (Side == ETacSide::None)
	{
		return;
	}
	const UTacFactionDefinition& Faction = UTacContent::Get().GetFaction(Side);
	if (Faction.BodyMesh)
	{
		GetMesh()->SetSkeletalMeshAsset(Faction.BodyMesh);
		for (int32 Slot = 0; Slot < Faction.BodyMaterials.Num(); ++Slot)
		{
			GetMesh()->SetMaterial(Slot, Faction.BodyMaterials[Slot]);
		}
	}
	if (Faction.ArmsMesh)
	{
		Arms->SetSkeletalMeshAsset(Faction.ArmsMesh);
		for (int32 Slot = 0; Slot < Faction.ArmsMaterials.Num(); ++Slot)
		{
			Arms->SetMaterial(Slot, Faction.ArmsMaterials[Slot]);
		}
	}
	if (UTacAnimInstance* ArmsAnimation = GetArmsAnimation())
	{
		ArmsAnimation->SetFirstPerson(true);
	}

	for (UStaticMeshComponent* Piece : GearMeshes)
	{
		Piece->DestroyComponent();
	}
	GearMeshes.Reset();
	GearNeedsHelmet.Reset();
	if (GetNetMode() != NM_DedicatedServer)
	{
		for (const FTacGearPiece& Piece : Faction.Gear)
		{
			UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
			Component->SetStaticMesh(Piece.Mesh);
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetCanEverAffectNavigation(false);
			Component->SetOwnerNoSee(true);
			Component->FirstPersonPrimitiveType = EFirstPersonPrimitiveType::WorldSpaceRepresentation;
			Component->SetupAttachment(GetMesh(), Piece.Bone);
			Component->SetRelativeTransform(Piece.Offset);
			Component->RegisterComponent();
			GearMeshes.Add(Component);
			GearNeedsHelmet.Add(Piece.bRequiresHelmet);
		}
	}
	OnRep_VisibleGear();
	NotifyWeaponChanged();
}

void ATacCharacter::UpdateVisibleGear()
{
	uint8 Gear = 0;
	Gear |= Health->GetArmor() > 0.f ? static_cast<uint8>(ETacVisibleGear::Vest) : 0;
	Gear |= Health->HasHelmet() ? static_cast<uint8>(ETacVisibleGear::Helmet) : 0;
	Gear |= Inventory->FindInSlot(ETacEquipSlot::Device) ? static_cast<uint8>(ETacVisibleGear::Device) : 0;
	if (Gear != VisibleGear)
	{
		VisibleGear = Gear;
		OnRep_VisibleGear();
	}
}

void ATacCharacter::OnRep_VisibleGear()
{
	const bool bHelmet = (VisibleGear & static_cast<uint8>(ETacVisibleGear::Helmet)) != 0;
	for (int32 Index = 0; Index < GearMeshes.Num(); ++Index)
	{
		GearMeshes[Index]->SetVisibility(!GearNeedsHelmet[Index] || bHelmet);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Intent
// ---------------------------------------------------------------------------------------------------------------------

void ATacCharacter::SetCrouchHeld(bool bHeld)
{
	if (bHeld && IsAlive())
	{
		Crouch();
	}
	else
	{
		UnCrouch();
	}
}

void ATacCharacter::SetWalkHeld(bool bHeld)
{
	GetTacMovement()->SetWantsToWalk(bHeld);
}

void ATacCharacter::SetSprintHeld(bool bHeld)
{
	bSprintHeld = bHeld;
	GetTacMovement()->SetWantsToSprint(bHeld);
}

void ATacCharacter::PressFire()
{
	Viewmodel->CancelInspect();
	// Shooting always ends a sprint. It resumes only when the key is pressed again, so it can never fight the trigger.
	GetTacMovement()->SetWantsToSprint(false);
	if (ATacWeapon* Weapon = Inventory->GetActiveWeapon(); Weapon && IsAlive())
	{
		Weapon->StartFire();
	}
}

void ATacCharacter::ReleaseFire()
{
	if (ATacWeapon* Weapon = Inventory->GetActiveWeapon())
	{
		Weapon->StopFire();
	}
}

void ATacCharacter::PressAltFire()
{
	Viewmodel->CancelInspect();
	if (ATacWeapon* Weapon = Inventory->GetActiveWeapon(); Weapon && IsAlive())
	{
		Weapon->StartAltFire();
	}
}

void ATacCharacter::ReleaseAltFire()
{
	if (ATacWeapon* Weapon = Inventory->GetActiveWeapon())
	{
		Weapon->StopAltFire();
	}
}

void ATacCharacter::Inspect()
{
	const ATacWeapon* Weapon = Inventory->GetActiveWeapon();
	if (Weapon && Weapon->IsReady() && !Weapon->IsReloading() && !Weapon->IsScoped() && IsAlive())
	{
		Viewmodel->PlayInspect();
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------------------------------------------------

UTacCharacterMovement* ATacCharacter::GetTacMovement() const
{
	return CastChecked<UTacCharacterMovement>(GetCharacterMovement());
}

bool ATacCharacter::IsSprinting() const
{
	if (GetLocalRole() == ROLE_SimulatedProxy)
	{
		// Input is not replicated to observers; the speed tells.
		const UTacCharacterMovement* Movement = GetTacMovement();
		return Movement->IsMovingOnGround() && Movement->Velocity.Size2D() > Movement->GetRunSpeed() * 1.08f;
	}
	return GetTacMovement()->IsSprinting();
}

bool ATacCharacter::IsInteracting() const
{
	return Interaction->IsInteracting();
}

bool ATacCharacter::IsMovementLocked() const
{
	if (!IsAlive() || Interaction->IsInteracting())
	{
		return true;
	}
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	return GameState && Tac::IsMovementLocked(GameState->GetPhase());
}

bool ATacCharacter::IsCombatAllowed() const
{
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	return !GameState || Tac::IsCombatAllowed(GameState->GetPhase());
}

bool ATacCharacter::IsFireBlocked(float Tolerance) const
{
	if (Interaction->IsInteracting())
	{
		return true;
	}
	const ATacWeapon* Weapon = Inventory->GetActiveWeapon();
	const float Recovery = Weapon && Weapon->GetDefinition() ? Weapon->GetDefinition()->SprintRecoveryTime : 0.f;
	return GetWorld()->GetTimeSeconds() - LastSprintTime < Recovery - Tolerance;
}

bool ATacCharacter::IsLocallyViewed() const
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}
	const APlayerController* Viewer = GetWorld()->GetFirstPlayerController();
	return Viewer && Viewer->IsLocalController() && Viewer->GetViewTarget() == this;
}

float ATacCharacter::GetWeaponSpeedScale() const
{
	const ATacWeapon* Weapon = Inventory->GetActiveWeapon();
	return Weapon ? Weapon->GetMoveSpeedScale() : 1.f;
}

FTacShooterStance ATacCharacter::GetShooterStance() const
{
	const UTacCharacterMovement* Movement = GetTacMovement();
	FTacShooterStance Stance;
	Stance.SpeedFraction = static_cast<float>(Movement->Velocity.Size2D()) / FMath::Max(Movement->GetRunSpeed(), 1.f);
	Stance.LandingPenalty = Movement->GetLandingPenalty();
	Stance.bCrouched = IsCrouched();
	Stance.bAirborne = Movement->IsFalling();
	return Stance;
}

FVector ATacCharacter::GetShotOrigin() const
{
	const FVector Location = GetActorLocation();
	return FVector(Location.X, Location.Y, Location.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + EyeHeight);
}

FRotator ATacCharacter::GetBaseAimRotation() const
{
	// Never the rendered camera: that includes recoil, flinch and other effects which must not steer bullets.
	if (const AController* CurrentController = GetController())
	{
		return CurrentController->GetControlRotation();
	}
	return FRotator(FRotator::NormalizeAxis(FRotator::DecompressAxisFromShort(GetRemoteViewPitch())), GetActorRotation().Yaw, 0.0);
}

const UTacMatchRules& ATacCharacter::GetMatchRules() const
{
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	return GameState ? GameState->GetRules() : UTacContent::Get().GetDefaultRules();
}

float ATacCharacter::GetBlindness() const
{
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - BlindStart);
	if (Elapsed >= BlindDuration || BlindDuration <= 0.f)
	{
		return 0.f;
	}
	// Full strength for the first half, then the picture comes back.
	const float Alpha = Elapsed / BlindDuration;
	return BlindStrength * (1.f - FMath::SmoothStep(0.45f, 1.f, Alpha));
}

// ---------------------------------------------------------------------------------------------------------------------
// Update
// ---------------------------------------------------------------------------------------------------------------------

void ATacCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsSprinting())
	{
		LastSprintTime = GetWorld()->GetTimeSeconds();
	}
	UpdateEyeHeight(DeltaSeconds);
	if (IsLocallyViewed())
	{
		UpdateCamera(DeltaSeconds);
	}
}

void ATacCharacter::UpdateEyeHeight(float DeltaSeconds)
{
	const UTacMovementConfig& Config = UTacContent::Get().GetMovement();
	const float Wanted = IsAlive() ? (IsCrouched() ? Config.CrouchedEyeHeight : Config.StandingEyeHeight) : 40.f;
	EyeHeight = FMath::FInterpTo(EyeHeight, Wanted, DeltaSeconds, IsAlive() ? Config.CrouchBlendSpeed : 5.f);
	LastEyeZ = GetShotOrigin().Z;
}

void ATacCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	// Crouching in the air pulls the feet up instead of lowering the head. Keep the eyes where they were and blend from there.
	const double FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	EyeHeight = FMath::Clamp(static_cast<float>(LastEyeZ - FeetZ), 60.f, 200.f);
}

void ATacCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	const double FeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	EyeHeight = FMath::Clamp(static_cast<float>(LastEyeZ - FeetZ), 60.f, 200.f);
}

void ATacCharacter::UpdateCamera(float DeltaSeconds)
{
	Viewmodel->UpdateView(DeltaSeconds);

	const FRotator View = (GetBaseAimRotation() + Viewmodel->GetCameraOffset()).GetNormalized();
	Camera->SetWorldLocationAndRotation(GetShotOrigin() + FVector(0., 0., Viewmodel->GetCameraDrop()), View);

	const ATacFirearm* Firearm = Cast<ATacFirearm>(Inventory->GetActiveWeapon());
	const float WantedZoom = Firearm ? Firearm->GetZoomFactor() : 1.f;
	CurrentZoom = FMath::FInterpTo(CurrentZoom, WantedZoom, DeltaSeconds, 18.f);

	// Zoom is a magnification, so it has to act on the tangent of the angle, not on the angle itself.
	const float BaseFOV = UTacUserSettings::Get().FieldOfView;
	const float HalfTan = FMath::Tan(FMath::DegreesToRadians(BaseFOV * 0.5f)) / CurrentZoom;
	Camera->SetFieldOfView(FMath::RadiansToDegrees(2.f * FMath::Atan(HalfTan)));
}

// ---------------------------------------------------------------------------------------------------------------------
// Damage
// ---------------------------------------------------------------------------------------------------------------------

uint8 ATacCharacter::GetHitDirection(const FVector& Origin) const
{
	const FVector Local = GetActorTransform().InverseTransformVectorNoScale((Origin - GetActorLocation()).GetSafeNormal2D());
	if (FMath::Abs(Local.X) >= FMath::Abs(Local.Y))
	{
		return Local.X >= 0.0 ? 0 : 2;
	}
	return Local.Y >= 0.0 ? 1 : 3;
}

FTacDamageResult ATacCharacter::ReceiveDamage(const FTacDamageInfo& InInfo, const FVector& HitPoint)
{
	if (!HasAuthority() || !IsAlive())
	{
		return FTacDamageResult();
	}

	FTacDamageInfo Info = InInfo;
	ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>();
	if (GameMode)
	{
		Info.Damage *= GameMode->GetDamageScale(*this, Info);
	}
	if (Info.Damage <= 0.f)
	{
		return FTacDamageResult();
	}

	const FTacDamageResult Result = Health->ApplyDamage(Info);
	const ATacGameState* GameState = GetWorld()->GetGameState<ATacGameState>();
	ATacPlayerState* Attacker = Info.Instigator ? Info.Instigator->GetPlayerState<ATacPlayerState>() : nullptr;
	if (Attacker && Attacker->GetTeam() != Team && GameState && Tac::IsRoundActive(GameState->GetPhase()))
	{
		Attacker->EditStats().Damage += FMath::RoundToInt(Result.HealthLost);
		Attacker->RoundDamage += Result.HealthLost;
	}

	MulticastHit(HitPoint, Info.Region, GetHitDirection(Info.Origin));
	if (ATacPlayerController* Victim = GetController<ATacPlayerController>())
	{
		Victim->ClientDamageTaken(Info.Origin, Result.HealthLost, Result.ArmorLost);
	}
	if (Result.bKilled)
	{
		Die(Info);
	}
	return Result;
}

float ATacCharacter::TakeDamage(float DamageAmount, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	// Entry point for engine-driven damage. Everything the game itself does goes through ReceiveDamage directly.
	FTacDamageInfo Info;
	Info.Damage = DamageAmount;
	Info.Instigator = EventInstigator;
	Info.Origin = DamageCauser ? DamageCauser->GetActorLocation() : GetActorLocation();
	Info.bEnvironmental = !EventInstigator;
	return ReceiveDamage(Info, GetActorLocation()).HealthLost;
}

void ATacCharacter::FellOutOfWorld(const UDamageType& DamageType)
{
	if (HasAuthority() && IsAlive())
	{
		FTacDamageInfo Info;
		Info.Damage = 10000.f;
		Info.Origin = GetActorLocation();
		Info.bEnvironmental = true;
		ReceiveDamage(Info, GetActorLocation());
	}
	GetCharacterMovement()->DisableMovement();
}

void ATacCharacter::HandleLanded(float FallSpeed)
{
	if (FallSpeed > 220.f)
	{
		Footsteps->PlayLanding(FallSpeed);
		if (IsLocallyViewed())
		{
			Viewmodel->OnLanded(FallSpeed);
		}
	}

	const UTacMovementConfig& Config = UTacContent::Get().GetMovement();
	if (HasAuthority() && FallSpeed > Config.FallDamageMinSpeed)
	{
		FTacDamageInfo Info;
		Info.Damage = 100.f * FMath::GetRangePct(Config.FallDamageMinSpeed, Config.FallDamageLethalSpeed, FallSpeed);
		Info.Region = ETacHitRegion::Leg;
		Info.Origin = GetActorLocation();
		Info.bEnvironmental = true;
		ReceiveDamage(Info, GetActorLocation());
	}
}

void ATacCharacter::Die(const FTacDamageInfo& Info)
{
	Interaction->CancelInteraction();
	Inventory->DropEverything();
	Hitboxes->SetHittable(false);

	Death.bDead = true;
	Death.Direction = GetHitDirection(Info.Origin);
	ForceNetUpdate();
	OnRep_Death();

	if (ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>())
	{
		GameMode->OnCharacterKilled(*this, Info);
	}
}

void ATacCharacter::Revive()
{
	Health->SetVitals(UTacHealthComponent::MaxHealth, Health->GetArmor(), Health->HasHelmet());
	Death = FTacDeathState();
	Hitboxes->SetHittable(true);
	OnRep_Death();
}

void ATacCharacter::OnRep_Death()
{
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->SetCollisionResponseToChannel(ECC_Pawn, Death.bDead ? ECR_Ignore : ECR_Block);
	Hitboxes->SetHittable(!Death.bDead);

	UTacAnimInstance* Animation = GetBodyAnimation();
	Arms->SetHiddenInGame(Death.bDead, true);
	if (!Death.bDead)
	{
		StopRagdoll();
		if (Animation)
		{
			Animation->PlayDeath(nullptr);
		}
		return;
	}

	if (GetNetMode() != NM_DedicatedServer)
	{
		constexpr float StaggerTime = 0.22f;
		GetWorldTimerManager().SetTimer(RagdollTimer, this, &ATacCharacter::StartRagdoll, StaggerTime);
	}
	GetTacMovement()->StopMovementImmediately();

	const UTacAnimationSet* Set = Animation ? Animation->GetAnimationSet() : nullptr;
	if (Set)
	{
		const auto PickClip = [](const TArray<TObjectPtr<UAnimSequence>>& Clips) -> UAnimSequence*
		{
			return Clips.Num() > 0 ? Clips[FMath::RandRange(0, Clips.Num() - 1)].Get() : nullptr;
		};
		UAnimSequence* Clip = nullptr;
		switch (Death.Direction)
		{
		case 1:		Clip = Set->DeathRight; break;
		case 2:		Clip = PickClip(Set->DeathBack); break;
		case 3:		Clip = Set->DeathLeft; break;
		default:	Clip = PickClip(Set->DeathFront); break;
		}
		Animation->PlayDeath(Clip ? Clip : PickClip(Set->DeathFront));
	}

	if (UTacEffectsSubsystem* Effects = GetWorld()->GetSubsystem<UTacEffectsSubsystem>())
	{
		const UTacPresentationSet& Presentation = UTacContent::Get().GetPresentation();
		Effects->PlaySound(Presentation.DeathSound, GetActorLocation(), Presentation.FootstepAttenuation);
	}
}

void ATacCharacter::ClearJumpInput(float DeltaTime)
{
	// A jump pressed shortly before landing stays pressed until the feet touch the ground, so it is carried out on the
	// very first move on the floor. JumpKeyHoldTime and the flag travel with every saved move, the server agrees.
	const UTacCharacterMovement* Movement = GetTacMovement();
	if (bPressedJump && !bWasJumping && Movement->IsFalling() && JumpCurrentCount >= JumpMaxCount && JumpKeyHoldTime + DeltaTime < Movement->GetJumpBufferTime())
	{
		JumpKeyHoldTime += DeltaTime;
		return;
	}
	Super::ClearJumpInput(DeltaTime);
}

void ATacCharacter::StopJumping()
{
	// Every jump has the same height, so letting go of the key has nothing to stop. Ignoring it lets a wheel notch, which
	// presses and releases within one frame, jump at all, and keeps a jump pressed just before landing alive for the
	// landing. The flag still expires: ClearJumpInput drops it after the first move, or after the buffer time in the air.
}

void ATacCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	// Landing resets the jump state, which would throw the buffered jump away.
	const bool bKeepJump = bPressedJump && PrevMovementMode == MOVE_Falling && GetTacMovement()->IsMovingOnGround();
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	if (bKeepJump)
	{
		bPressedJump = true;
	}
}

void ATacCharacter::StartRagdoll()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Death.bDead || !Body->GetPhysicsAsset())
	{
		return;
	}
	// Touches the level and itself, nothing else: a body must never block a player, a bullet or a grenade.
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Body->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
	Body->SetCollisionEnabled(ECollisionEnabled::PhysicsOnly);
	Body->SetSimulatePhysics(true);

	// Pushed away from the shooter.
	const FVector Directions[] = { FVector::BackwardVector, FVector::LeftVector, FVector::ForwardVector, FVector::RightVector };
	const FVector Push = GetActorRotation().RotateVector(Directions[FMath::Min<int32>(Death.Direction, 3)]);
	Body->SetAllPhysicsLinearVelocity(Push * 170.0 + FVector(0.0, 0.0, -60.0));
	Body->AddImpulse(Push * 130.0, TEXT("spine_05"), true);
}

void ATacCharacter::StopRagdoll()
{
	GetWorldTimerManager().ClearTimer(RagdollTimer);
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body->IsSimulatingPhysics())
	{
		return;
	}
	Body->SetSimulatePhysics(false);
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::KeepWorldTransform);
	Body->SetRelativeTransform(GetDefault<ATacCharacter>(GetClass())->GetMesh()->GetRelativeTransform());
}

void ATacCharacter::MulticastHit_Implementation(FVector_NetQuantize Location, ETacHitRegion Region, uint8 Direction)
{
	if (GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	UTacAnimInstance* Animation = GetBodyAnimation();
	const UTacAnimationSet* Set = Animation ? Animation->GetAnimationSet() : nullptr;
	if (Set && IsAlive())
	{
		const TArray<TObjectPtr<UAnimSequence>>& Clips = Direction == 2 ? Set->HitBack : Set->HitFront;
		if (Clips.Num() > 0)
		{
			Animation->PlayAction(ETacBodyAction::HitReact, Clips[FMath::RandRange(0, Clips.Num() - 1)]);
		}
	}
}

void ATacCharacter::ApplyBlindness(float Strength, float Duration)
{
	if (!HasAuthority())
	{
		return;
	}
	if (ATacBotController* Bot = GetController<ATacBotController>())
	{
		Bot->Blind(Duration * 0.75f);
	}
	else if (GetController())
	{
		ClientBlind(Strength, Duration);
	}
}

void ATacCharacter::ClientBlind_Implementation(float Strength, float Duration)
{
	// A weak flash never shortens a strong one that is still active.
	if (Strength >= GetBlindness())
	{
		BlindStart = GetWorld()->GetTimeSeconds();
		BlindStrength = Strength;
		BlindDuration = Duration;
	}
	if (Strength > 0.4f)
	{
		UGameplayStatics::PlaySound2D(this, UTacContent::Get().GetPresentation().FlashRing, Strength);
	}
}

void ATacCharacter::ReportNoise(float Radius)
{
	if (const ATacGameMode* GameMode = GetWorld()->GetAuthGameMode<ATacGameMode>())
	{
		GameMode->GetBots()->ReportNoise(*this, Radius);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Presentation events
// ---------------------------------------------------------------------------------------------------------------------

UTacAnimInstance* ATacCharacter::GetBodyAnimation() const
{
	return Cast<UTacAnimInstance>(GetMesh()->GetAnimInstance());
}

UTacAnimInstance* ATacCharacter::GetArmsAnimation() const
{
	return Cast<UTacAnimInstance>(Arms->GetAnimInstance());
}

void ATacCharacter::NotifyWeaponChanged()
{
	ATacWeapon* Weapon = Inventory->GetActiveWeapon();
	const UTacWeaponDefinition* Definition = Weapon ? Weapon->GetDefinition() : nullptr;
	if (!Definition || !Definition->Animations)
	{
		return;
	}
	Weapon->RefreshAttachment();
	for (UTacAnimInstance* Animation : { GetBodyAnimation(), GetArmsAnimation() })
	{
		if (Animation)
		{
			Animation->SetAnimationSet(Definition->Animations);
			Animation->SetSupportGrip(*Definition);
			Animation->StopAction(ETacBodyAction::Reload);
		}
	}
	if (UTacAnimInstance* Animation = GetBodyAnimation())
	{
		Animation->PlayAction(ETacBodyAction::Equip, Definition->Animations->Equip, Definition->EquipTime);
	}
	if (UTacAnimInstance* Animation = GetArmsAnimation())
	{
		Animation->SetFirstPerson(true);
	}
	Viewmodel->OnWeaponChanged();
}

void ATacCharacter::NotifyWeaponFired()
{
	if (IsLocallyViewed())
	{
		Viewmodel->OnWeaponFired();
		return;
	}
	UTacAnimInstance* Animation = GetBodyAnimation();
	if (const UTacAnimationSet* Set = Animation ? Animation->GetAnimationSet() : nullptr)
	{
		Animation->PlayAction(ETacBodyAction::Fire, Set->Fire);
	}
}

void ATacCharacter::NotifyReload(float Duration)
{
	Viewmodel->CancelInspect();
	for (UTacAnimInstance* Animation : { GetBodyAnimation(), GetArmsAnimation() })
	{
		if (const UTacAnimationSet* Set = Animation ? Animation->GetAnimationSet() : nullptr)
		{
			Animation->PlayAction(ETacBodyAction::Reload, Set->Reload, Duration);
		}
	}
}

void ATacCharacter::NotifyReloadCancelled()
{
	for (UTacAnimInstance* Animation : { GetBodyAnimation(), GetArmsAnimation() })
	{
		if (Animation)
		{
			Animation->StopAction(ETacBodyAction::Reload);
		}
	}
}

void ATacCharacter::NotifyStrike(bool bThrust, uint8 Variant, float WindUp)
{
	Viewmodel->CancelInspect();
	if (IsLocallyViewed())
	{
		// First person is scripted by the viewmodel: a full-body clip would carry the arms out of view.
		Viewmodel->OnStrike(bThrust, WindUp);
	}
	if (UTacAnimInstance* Animation = GetBodyAnimation())
	{
		// The arm is swung procedurally from the shoulder; an animation set may still add a clip of its own.
		Animation->PlayStrike(bThrust, WindUp);
		const UTacAnimationSet* Set = Animation->GetAnimationSet();
		UAnimSequence* Clip = !Set ? nullptr : (bThrust ? Set->Thrust.Get() : (Set->Slash.Num() > 0 ? Set->Slash[Variant % Set->Slash.Num()].Get() : nullptr));
		if (Clip)
		{
			Animation->PlayAction(ETacBodyAction::Strike, Clip, WindUp + 0.32f);
		}
	}
}

void ATacCharacter::NotifyThrow()
{
	for (UTacAnimInstance* Animation : { GetBodyAnimation(), GetArmsAnimation() })
	{
		if (const UTacAnimationSet* Set = Animation ? Animation->GetAnimationSet() : nullptr)
		{
			Animation->PlayAction(ETacBodyAction::Throw, Set->Throw, 0.55f);
		}
	}
}
