#include "Cosmetics/TacLocker.h"

#include "Core/TacContent.h"
#include "Data/TacItemDefinition.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FPSgame.h"
#include "JsonObjectConverter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

// ---------------------------------------------------------------------------------------------------------------------
// Locker logic
// ---------------------------------------------------------------------------------------------------------------------

FTacLocker::FTacLocker(const FString& InPath)
	: Path(InPath)
{
}

void FTacLocker::Load()
{
	Data = FTacLockerData();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Path))
	{
		return;
	}
	if (!FJsonObjectConverter::JsonObjectStringToUStruct(Text, &Data))
	{
		UE_LOG(LogTac, Warning, TEXT("Ignoring unreadable locker %s"), *Path);
		Data = FTacLockerData();
		return;
	}
	// A hand-edited file must not break the interface.
	Data.Coins = FMath::Max(0, Data.Coins);
	Data.Items.RemoveAll([](const FTacOwnedSkin& Item) { return Item.Skin.IsNone(); });
	for (FTacOwnedSkin& Item : Data.Items)
	{
		if (!Item.Id.IsValid())
		{
			Item.Id = FGuid::NewGuid();
		}
	}
}

bool FTacLocker::Save() const
{
	FString Text;
	if (!FJsonObjectConverter::UStructToJsonObjectString(Data, Text) || !FFileHelper::SaveStringToFile(Text, *Path))
	{
		UE_LOG(LogTac, Warning, TEXT("Could not write locker %s"), *Path);
		return false;
	}
	return true;
}

void FTacLocker::AddCoins(int32 Amount, bool bFromRound)
{
	if (Amount <= 0)
	{
		return;
	}
	Data.Coins += Amount;
	Data.CoinsEarned += Amount;
	Data.RoundsRewarded += bFromRound ? 1 : 0;
}

ETacUnboxResult FTacLocker::OpenCase(const UTacCaseDefinition& Case, FRandomStream& Random, FTacOwnedSkin& OutItem)
{
	if (Data.Coins < Case.Price)
	{
		return ETacUnboxResult::NotEnoughCoins;
	}
	const UTacSkinDefinition* Skin = Case.Roll(Random);
	if (!Skin)
	{
		return ETacUnboxResult::EmptyCase;
	}
	Data.Coins -= Case.Price;
	++Data.CasesOpened;
	OutItem.Id = FGuid::NewGuid();
	OutItem.Skin = Skin->GetFName();
	OutItem.FromCase = Case.GetFName();
	OutItem.AcquiredUtc = FDateTime::UtcNow();
	Data.Items.Add(OutItem);
	return ETacUnboxResult::Success;
}

const FTacOwnedSkin& FTacLocker::Grant(const UTacSkinDefinition& Skin)
{
	FTacOwnedSkin& Item = Data.Items.AddDefaulted_GetRef();
	Item.Id = FGuid::NewGuid();
	Item.Skin = Skin.GetFName();
	Item.AcquiredUtc = FDateTime::UtcNow();
	return Item;
}

int32 FTacLocker::Scrap(const FGuid& Id, const UTacCosmeticsCatalog& Catalog)
{
	const int32 Index = Data.Items.IndexOfByPredicate([&Id](const FTacOwnedSkin& Item) { return Item.Id == Id; });
	if (Index == INDEX_NONE)
	{
		return 0;
	}
	const FName SkinName = Data.Items[Index].Skin;
	const UTacSkinDefinition* Skin = Catalog.FindSkin(SkinName);
	const int32 Value = Skin ? Catalog.GetScrapValue(Skin->Rarity) : 0;
	Data.Items.RemoveAt(Index);
	Data.Coins += Value;

	// The last copy of an equipped finish takes the finish off the weapon with it.
	if (CountOwned(SkinName) == 0)
	{
		for (auto It = Data.Equipped.CreateIterator(); It; ++It)
		{
			if (It.Value() == SkinName)
			{
				It.RemoveCurrent();
			}
		}
	}
	return Value;
}

bool FTacLocker::Equip(const UTacSkinDefinition& Skin)
{
	if (!Skin.Weapon || CountOwned(Skin.GetFName()) == 0)
	{
		return false;
	}
	Data.Equipped.Add(Skin.Weapon->GetFName(), Skin.GetFName());
	return true;
}

void FTacLocker::Unequip(const UTacWeaponDefinition& Weapon)
{
	Data.Equipped.Remove(Weapon.GetFName());
}

FName FTacLocker::GetEquipped(const UTacWeaponDefinition& Weapon) const
{
	const FName* Found = Data.Equipped.Find(Weapon.GetFName());
	return Found ? *Found : NAME_None;
}

int32 FTacLocker::CountOwned(FName Skin) const
{
	int32 Count = 0;
	for (const FTacOwnedSkin& Item : Data.Items)
	{
		Count += Item.Skin == Skin ? 1 : 0;
	}
	return Count;
}

const FTacOwnedSkin* FTacLocker::FindItem(const FGuid& Id) const
{
	return Data.Items.FindByPredicate([&Id](const FTacOwnedSkin& Item) { return Item.Id == Id; });
}

TArray<FTacSkinChoice> FTacLocker::BuildChoices(const UTacCosmeticsCatalog& Catalog, const UTacItemCatalog& Items) const
{
	TArray<FTacSkinChoice> Choices;
	for (const TPair<FName, FName>& Entry : Data.Equipped)
	{
		const UTacSkinDefinition* Skin = Catalog.FindSkin(Entry.Value);
		const uint8 Item = Skin ? Items.IndexOf(Skin->Weapon) : UTacItemCatalog::InvalidIndex;
		if (Skin && Item != UTacItemCatalog::InvalidIndex && CountOwned(Entry.Value) > 0)
		{
			FTacSkinChoice& Choice = Choices.AddDefaulted_GetRef();
			Choice.Item = Item;
			Choice.Skin = Catalog.IndexOf(Skin);
		}
	}
	return Choices;
}

// ---------------------------------------------------------------------------------------------------------------------
// Subsystem
// ---------------------------------------------------------------------------------------------------------------------

UTacLockerSubsystem* UTacLockerSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? UGameInstance::GetSubsystem<UTacLockerSubsystem>(World->GetGameInstance()) : nullptr;
}

FString UTacLockerSubsystem::GetDefaultPath()
{
	return FPaths::ProjectSavedDir() / TEXT("Profile") / TEXT("Locker.json");
}

void UTacLockerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Locker = MakeUnique<FTacLocker>(GetDefaultPath());
	Locker->Load();
	Random.Initialize(static_cast<int32>(FPlatformTime::Cycles() ^ static_cast<uint32>(FDateTime::UtcNow().GetTicks())));
}

void UTacLockerSubsystem::Deinitialize()
{
	Locker.Reset();
	Super::Deinitialize();
}

void UTacLockerSubsystem::Commit()
{
	Locker->Save();
	OnChanged.Broadcast();
}

void UTacLockerSubsystem::AwardRoundCoins(int32 Amount)
{
	LastRoundCoins = FMath::Max(0, Amount);
	MatchCoins += LastRoundCoins;
	Locker->AddCoins(Amount, true);
	Commit();
}

void UTacLockerSubsystem::GrantCoins(int32 Amount)
{
	Locker->AddCoins(Amount, false);
	Commit();
}

void UTacLockerSubsystem::GrantSkin(const UTacSkinDefinition& Skin)
{
	Locker->Grant(Skin);
	Commit();
}

ETacUnboxResult UTacLockerSubsystem::OpenCase(const UTacCaseDefinition& Case, FTacOwnedSkin& OutItem)
{
	const ETacUnboxResult Result = Locker->OpenCase(Case, Random, OutItem);
	if (Result == ETacUnboxResult::Success)
	{
		UE_LOG(LogTac, Log, TEXT("Opened %s: %s"), *Case.GetName(), *OutItem.Skin.ToString());
		Commit();
	}
	return Result;
}

int32 UTacLockerSubsystem::Scrap(const FGuid& Id)
{
	const int32 Value = Locker->Scrap(Id, UTacContent::Get().GetCosmetics());
	if (Value > 0 || !Locker->FindItem(Id))
	{
		Commit();
	}
	return Value;
}

bool UTacLockerSubsystem::Equip(const UTacSkinDefinition& Skin)
{
	if (!Locker->Equip(Skin))
	{
		return false;
	}
	Commit();
	return true;
}

void UTacLockerSubsystem::Unequip(const UTacWeaponDefinition& Weapon)
{
	Locker->Unequip(Weapon);
	Commit();
}

const UTacSkinDefinition* UTacLockerSubsystem::GetEquippedSkin(const UTacWeaponDefinition& Weapon) const
{
	const FName Name = Locker->GetEquipped(Weapon);
	return Name.IsNone() ? nullptr : UTacContent::Get().GetCosmetics().FindSkin(Name);
}
