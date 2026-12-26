#include "Hud/TacLoadoutRail.h"

#include "Character/TacCharacter.h"
#include "Character/TacInventoryComponent.h"
#include "Cosmetics/TacCosmetics.h"
#include "Data/TacItemDefinition.h"
#include "Equipment/TacThrowable.h"
#include "Weapons/TacFirearm.h"
#include "Widgets/TacGauge.h"

#define LOCTEXT_NAMESPACE "TacLoadoutRail"

namespace
{
	constexpr float RailWidth = 290.f;

	/** Indexed by ETacEquipSlot. */
	const FName SlotBindings[] = { TEXT("SlotPrimary"), TEXT("SlotSidearm"), TEXT("SlotMelee"), TEXT("SlotUtility"), TEXT("SlotDevice") };
	static_assert(UE_ARRAY_COUNT(SlotBindings) == static_cast<int32>(ETacEquipSlot::None), "one binding per slot");
}

UWidget* UTacLoadoutRail::Build()
{
	Rows = Make<UVerticalBox>();
	return MakeSized(Rows, RailWidth, 0.f);
}

UWidget* UTacLoadoutRail::MakeItemRow(const ATacWeapon& Weapon, bool bActive)
{
	const UTacWeaponDefinition& Item = *Weapon.GetDefinition();
	const bool bUtility = Item.Slot == ETacEquipSlot::Utility;
	const ATacThrowable* Throwable = Cast<ATacThrowable>(&Weapon);

	UTextBlock* Key = MakeText(TacStyle::GetKeyName(SlotBindings[static_cast<int32>(Item.Slot)]), ETacFont::Strong, 10.f, bActive ? TacStyle::Accent : TacStyle::TextFaint);
	UTextBlock* Name = MakeText(Throwable && Throwable->GetCount() > 1 ? FText::Format(LOCTEXT("Count", "{0} x{1}"), Item.DisplayName, Throwable->GetCount()) : Item.DisplayName,
		ETacFont::Display, bActive ? 14.f : 11.5f, bActive ? TacStyle::Text : TacStyle::TextDim);
	const float IconHeight = bUtility ? (bActive ? 34.f : 22.f) : (bActive ? 32.f : 22.f);
	UImage* Icon = MakeItemIcon(IconHeight, bActive ? TacStyle::Text : TacStyle::WithAlpha(TacStyle::TextDim, 0.8f));
	SetItemIcon(*Icon, &Item, IconHeight);

	UHorizontalBox* Head = Make<UHorizontalBox>();
	Add(Head, MakeSized(Key, 18.f, 0.f));
	Add(Head, Name, FMargin(4.f, 0.f, 8.f, 0.f), VAlign_Center, 1.f);
	Add(Head, Icon);

	if (!bActive)
	{
		return MakePlate(Head, TacStyle::WithAlpha(TacStyle::Plate, 0.75f), FMargin(10.f, 3.f, 12.f, 3.f));
	}

	UVerticalBox* Open = Make<UVerticalBox>();
	Add(Open, Head);
	if (const UTacSkinDefinition* Finish = Weapon.GetSkin())
	{
		Add(Open, MakeText(Finish->DisplayName, ETacFont::Strong, 10.f, TacStyle::GetRarityColor(Finish->Rarity)), FMargin(22.f, -3.f, 0.f, 2.f));
	}
	if (Cast<ATacFirearm>(&Weapon))
	{
		Magazine = MakeText(FText::GetEmpty(), ETacFont::Display, 38.f, TacStyle::Text, ETextJustify::Right);
		Reserve = MakeText(FText::GetEmpty(), ETacFont::Display, 18.f, TacStyle::TextDim);
		AmmoBar = Make<UTacGauge>();
		const int32 Capacity = CastChecked<UTacFirearmDefinition>(&Item)->Ammo.MagazineSize;
		// One segment per round while they can still be told apart.
		AmmoBar->Setup(RailWidth - 24.f, 5.f, Capacity <= 35 ? Capacity : Capacity / 2);

		UHorizontalBox* Count = Make<UHorizontalBox>();
		Add(Count, Magazine, FMargin(), VAlign_Bottom);
		Add(Count, Reserve, FMargin(8.f, 0.f, 0.f, 7.f), VAlign_Bottom);
		Add(Open, Count, FMargin(0.f, -4.f, 0.f, 2.f), HAlign_Right);
		Add(Open, AmmoBar);
		ShownMagazine.Invalidate();
		ShownReserve.Invalidate();
	}
	else if (Item.Slot == ETacEquipSlot::Melee)
	{
		Add(Open, MakeText(LOCTEXT("StrikeHint", "Fire: slash   Scope: thrust   Behind: far harder"), ETacFont::Body, 9.5f, TacStyle::TextFaint, ETextJustify::Right), FMargin(0.f, 2.f, 0.f, 0.f));
	}
	else if (bUtility)
	{
		Add(Open, MakeText(LOCTEXT("ThrowHint", "Fire: throw   Scope: short lob"), ETacFont::Body, 9.5f, TacStyle::TextFaint, ETextJustify::Right), FMargin(0.f, 2.f, 0.f, 0.f));
	}
	UHorizontalBox* Framed = Make<UHorizontalBox>();
	Add(Framed, Open, FMargin(), VAlign_Center, 1.f);
	UHorizontalBox* Row = Make<UHorizontalBox>();
	Add(Row, MakePlate(Framed, TacStyle::PlateSolid, FMargin(10.f, 6.f, 12.f, 9.f)), FMargin(), VAlign_Fill, 1.f);
	Add(Row, MakeRule(3.f, 1.f, TacStyle::Accent), FMargin(), VAlign_Fill);
	return Row;
}

void UTacLoadoutRail::Rebuild(const FTacHudContext& Context)
{
	Rows->ClearChildren();
	Magazine = nullptr;
	Reserve = nullptr;
	AmmoBar = nullptr;
	const UTacInventoryComponent* Inventory = Context.Viewed->GetInventory();
	for (const ATacWeapon* Weapon : Inventory->GetWeapons())
	{
		if (Weapon && Weapon->GetDefinition() && Weapon->GetDefinition()->Slot != ETacEquipSlot::None)
		{
			Add(Rows, MakeItemRow(*Weapon, Weapon == Inventory->GetActiveWeapon()), FMargin(0.f, 3.f, 0.f, 0.f));
		}
	}
}

void UTacLoadoutRail::RefreshAmmo(const ATacWeapon* Active)
{
	const ATacFirearm* Firearm = Cast<ATacFirearm>(Active);
	if (!Firearm || !Firearm->GetFirearm() || !Magazine)
	{
		return;
	}
	const int32 Capacity = FMath::Max(1, Firearm->GetFirearm()->Ammo.MagazineSize);
	const int32 Loaded = Firearm->GetMagazineAmmo();
	const bool bReloading = Firearm->IsReloading();
	if (ShownMagazine.Update(Loaded * 2 + (bReloading ? 1 : 0)))
	{
		const bool bLow = Loaded * 4 <= Capacity;
		const FLinearColor Color = bReloading ? TacStyle::TextDim : (Loaded == 0 ? TacStyle::Danger : (bLow ? TacStyle::Amber : TacStyle::Text));
		Magazine->SetText(FText::AsNumber(Loaded));
		Magazine->SetColorAndOpacity(FSlateColor(Color));
		AmmoBar->SetColor(bReloading ? TacStyle::TextDim : (bLow ? Color : TacStyle::Accent));
	}
	if (ShownReserve.Update(Firearm->GetReserveAmmo()))
	{
		Reserve->SetText(FText::Format(LOCTEXT("Reserve", "/ {0}"), Firearm->GetReserveAmmo()));
	}
	// While reloading the bar shows the progress of the reload instead of the magazine.
	AmmoBar->SetFraction(bReloading ? Firearm->GetReloadAlpha() : static_cast<float>(Loaded) / Capacity);
}

void UTacLoadoutRail::Refresh(const FTacHudContext& Context, float DeltaSeconds)
{
	const bool bShow = Context.Viewed && Context.Viewed->IsAlive();
	ShowElement(bShow);
	if (!bShow)
	{
		ShownInventory.Invalidate();
		return;
	}

	const UTacInventoryComponent* Inventory = Context.Viewed->GetInventory();
	uint32 Identity = PointerHash(Inventory->GetActiveWeapon(), GetTypeHash(Context.bSpectating));
	for (const ATacWeapon* Weapon : Inventory->GetWeapons())
	{
		const ATacThrowable* Throwable = Cast<ATacThrowable>(Weapon);
		Identity = HashCombineFast(PointerHash(Weapon, Identity), Throwable ? Throwable->GetCount() : (Weapon && Weapon->GetDefinition() ? 1 + Weapon->GetSkinIndex() : 0));
	}
	if (ShownInventory.Update(Identity))
	{
		Rebuild(Context);
	}
	// Ammunition of other players is not replicated, so the numbers stay empty while spectating on a client.
	if (!Context.bSpectating || Context.Viewed->HasAuthority())
	{
		RefreshAmmo(Inventory->GetActiveWeapon());
	}
}

#undef LOCTEXT_NAMESPACE
