#include "Weapons/TacWeapon.h"

#include "Animation/AnimSequence.h"
#include "Character/TacAnimInstance.h"
#include "Character/TacCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/TacContent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Data/TacAnimationSet.h"
#include "Data/TacItemDefinition.h"
#include "Data/TacPresentationSet.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Settings/TacProjectSettings.h"
#include "Sound/SoundBase.h"

const FName ATacWeapon::GripSocket(TEXT("HandGrip_R"));

ATacWeapon::ATacWeapon()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetNetUpdateFrequency(30.f);
	SetMinNetUpdateFrequency(5.f);

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	const auto MakeMesh = [this](const TCHAR* Name, USceneComponent* Parent, bool bFirstPerson)
	{
		UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Mesh->SetupAttachment(Parent);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Mesh->SetGenerateOverlapEvents(false);
		Mesh->SetCanEverAffectNavigation(false);
		Mesh->SetVisibility(false, false);
		Mesh->FirstPersonPrimitiveType = bFirstPerson ? EFirstPersonPrimitiveType::FirstPerson : EFirstPersonPrimitiveType::WorldSpaceRepresentation;
		Mesh->SetOnlyOwnerSee(bFirstPerson);
		Mesh->SetOwnerNoSee(!bFirstPerson);
		Mesh->SetCastShadow(!bFirstPerson);
		return Mesh;
	};

	WorldBody = MakeMesh(TEXT("WorldBody"), RootComponent, false);
	WorldMagazine = MakeMesh(TEXT("WorldMagazine"), WorldBody, false);
	ViewBody = MakeMesh(TEXT("ViewBody"), RootComponent, true);
	ViewMagazine = MakeMesh(TEXT("ViewMagazine"), ViewBody, true);
}

void ATacWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATacWeapon, Definition, COND_InitialOnly);
	DOREPLIFETIME(ATacWeapon, Skin);
}

void ATacWeapon::InitializeWeapon(const UTacWeaponDefinition* InDefinition, uint16 InSkin, bool bInSkinLocked)
{
	Definition = InDefinition;
	Skin = InSkin;
	bSkinLocked = bInSkinLocked;
}

void ATacWeapon::SetSkin(uint16 InSkin, bool bLock)
{
	bSkinLocked = bLock;
	if (Skin != InSkin)
	{
		Skin = InSkin;
		OnRep_Skin();
	}
}

const UTacSkinDefinition* ATacWeapon::GetSkin() const
{
	const UTacSkinDefinition* Found = Skin != NoSkin ? UTacContent::Get().GetCosmetics().GetSkin(Skin) : nullptr;
	return Found && Found->Weapon == Definition ? Found : nullptr;
}

void ATacWeapon::OnRep_Skin()
{
	if (Definition)
	{
		TacCosmetics::ApplySkin(GetSkin(), { WorldBody.Get(), WorldMagazine.Get(), ViewBody.Get(), ViewMagazine.Get() });
	}
}

void ATacWeapon::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	if (Definition)
	{
		OnRep_Definition();
	}
}

void ATacWeapon::BeginPlay()
{
	Super::BeginPlay();
	RefreshAttachment();
	UpdateVisibility();
}

void ATacWeapon::Destroyed()
{
	bEquipped = false;
	Super::Destroyed();
}

void ATacWeapon::OnRep_Definition()
{
	if (!Definition)
	{
		return;
	}
	for (UStaticMeshComponent* Body : { WorldBody.Get(), ViewBody.Get() })
	{
		Body->SetStaticMesh(Definition->Presentation.BodyMesh);
	}
	for (UStaticMeshComponent* Magazine : { WorldMagazine.Get(), ViewMagazine.Get() })
	{
		Magazine->SetStaticMesh(Definition->Presentation.MagazineMesh);
	}
	OnRep_Skin();
	OnDefinitionReady();
	RefreshAttachment();
}

void ATacWeapon::OnRep_Owner()
{
	Super::OnRep_Owner();
	RefreshAttachment();
	UpdateVisibility();
}

ATacCharacter* ATacWeapon::GetCharacter() const
{
	return Cast<ATacCharacter>(GetOwner());
}

void ATacWeapon::RefreshAttachment()
{
	const ATacCharacter* Character = GetCharacter();
	if (!Character || !Definition)
	{
		return;
	}
	const UAnimSequence* Idle = Definition->Animations ? Definition->Animations->Idle : nullptr;
	const FQuat Turn = Definition->Presentation.GripRotation.Quaternion();
	const auto Attach = [Idle, &Turn](UStaticMeshComponent& Body, USkeletalMeshComponent& Parent)
	{
		Body.AttachToComponent(&Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GripSocket);
		const USkeletalMesh* Skin = Parent.GetSkeletalMeshAsset();
		if (Skin && Idle)
		{
			Body.SetRelativeRotation(UTacAnimInstance::GetGripAlignment(*Skin, *Idle, GripSocket) * Turn);
		}
	};
	Attach(*WorldBody, *Character->GetMesh());
	Attach(*ViewBody, *Character->GetArmsMesh());
}

void ATacWeapon::UpdateVisibility()
{
	for (UStaticMeshComponent* Mesh : { WorldBody.Get(), WorldMagazine.Get(), ViewBody.Get(), ViewMagazine.Get() })
	{
		Mesh->SetVisibility(bEquipped, false);
	}
}

void ATacWeapon::OnEquipped()
{
	bEquipped = true;
	EquipFinishTime = GetNow() + (Definition ? Definition->EquipTime : 0.f);
	RefreshAttachment();
	UpdateVisibility();
	if (Definition)
	{
		PlayWeaponSound(Definition->Presentation.EquipSound, 0.7f);
	}
}

void ATacWeapon::OnUnequipped()
{
	bEquipped = false;
	UpdateVisibility();
}

bool ATacWeapon::IsReady() const
{
	// Only the remote authority needs slack; the machine that started the timer can be exact.
	const float Tolerance = HasAuthority() && !IsLocallyControlled() ? GetTimeTolerance() : 0.f;
	return bEquipped && GetNow() >= EquipFinishTime - Tolerance;
}

float ATacWeapon::GetEquipAlpha() const
{
	const float Duration = Definition ? Definition->EquipTime : 0.f;
	return Duration > 0.f ? FMath::Clamp(1.f - static_cast<float>(EquipFinishTime - GetNow()) / Duration, 0.f, 1.f) : 1.f;
}

float ATacWeapon::GetMoveSpeedScale() const
{
	return Definition ? Definition->MoveSpeedScale : 1.f;
}

bool ATacWeapon::IsLocallyControlled() const
{
	const ATacCharacter* Character = GetCharacter();
	return Character && Character->IsLocallyControlled();
}

double ATacWeapon::GetNow() const
{
	return GetWorld()->GetTimeSeconds();
}

float ATacWeapon::GetTimeTolerance()
{
	return UTacProjectSettings::Get().ActionTimeTolerance;
}

FVector ATacWeapon::GetMuzzleLocation() const
{
	const ATacCharacter* Character = GetCharacter();
	const FVector Offset = Definition ? Definition->Presentation.MuzzleOffset : FVector::ZeroVector;
	const UStaticMeshComponent* Mesh = Character && Character->IsLocallyViewed() ? ViewBody : WorldBody;
	return Mesh->GetComponentTransform().TransformPosition(Offset);
}

void ATacWeapon::PlayWeaponSound(USoundBase* Sound, float Volume) const
{
	const ATacCharacter* Character = GetCharacter();
	if (!Sound || !Character || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (Character->IsLocallyViewed())
	{
		UGameplayStatics::PlaySound2D(this, Sound, Volume);
	}
	else
	{
		UGameplayStatics::SpawnSoundAttached(Sound, Character->GetMesh(), TEXT("spine_05"), FVector::ZeroVector,
			EAttachLocation::SnapToTarget, true, Volume, 1.f, 0.f, UTacContent::Get().GetPresentation().WeaponAttenuation);
	}
}
