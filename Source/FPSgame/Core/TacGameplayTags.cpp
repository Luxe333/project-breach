#include "Core/TacGameplayTags.h"

namespace TacTags
{
	UE_DEFINE_GAMEPLAY_TAG(Input_Move, "Input.Move");
	UE_DEFINE_GAMEPLAY_TAG(Input_Look, "Input.Look");
	UE_DEFINE_GAMEPLAY_TAG(Input_Jump, "Input.Jump");
	UE_DEFINE_GAMEPLAY_TAG(Input_Crouch, "Input.Crouch");
	UE_DEFINE_GAMEPLAY_TAG(Input_Walk, "Input.Walk");
	UE_DEFINE_GAMEPLAY_TAG(Input_Sprint, "Input.Sprint");
	UE_DEFINE_GAMEPLAY_TAG(Input_Fire, "Input.Fire");
	UE_DEFINE_GAMEPLAY_TAG(Input_AltFire, "Input.AltFire");
	UE_DEFINE_GAMEPLAY_TAG(Input_Reload, "Input.Reload");
	UE_DEFINE_GAMEPLAY_TAG(Input_Inspect, "Input.Inspect");
	UE_DEFINE_GAMEPLAY_TAG(Input_Interact, "Input.Interact");
	UE_DEFINE_GAMEPLAY_TAG(Input_Drop, "Input.Drop");
	UE_DEFINE_GAMEPLAY_TAG(Input_SlotPrimary, "Input.Slot.Primary");
	UE_DEFINE_GAMEPLAY_TAG(Input_SlotSidearm, "Input.Slot.Sidearm");
	UE_DEFINE_GAMEPLAY_TAG(Input_SlotMelee, "Input.Slot.Melee");
	UE_DEFINE_GAMEPLAY_TAG(Input_SlotUtility, "Input.Slot.Utility");
	UE_DEFINE_GAMEPLAY_TAG(Input_SlotDevice, "Input.Slot.Device");
	UE_DEFINE_GAMEPLAY_TAG(Input_NextWeapon, "Input.NextWeapon");
	UE_DEFINE_GAMEPLAY_TAG(Input_PrevWeapon, "Input.PrevWeapon");
	UE_DEFINE_GAMEPLAY_TAG(Input_LastWeapon, "Input.LastWeapon");
	UE_DEFINE_GAMEPLAY_TAG(Input_BuyMenu, "Input.BuyMenu");
	UE_DEFINE_GAMEPLAY_TAG(Input_Scoreboard, "Input.Scoreboard");
	UE_DEFINE_GAMEPLAY_TAG(Input_Pause, "Input.Pause");

	UE_DEFINE_GAMEPLAY_TAG(Item, "Item");

	UE_DEFINE_GAMEPLAY_TAG(Announce_RoundStart, "Announce.RoundStart");
	UE_DEFINE_GAMEPLAY_TAG(Announce_RoundWon, "Announce.RoundWon");
	UE_DEFINE_GAMEPLAY_TAG(Announce_RoundLost, "Announce.RoundLost");
	UE_DEFINE_GAMEPLAY_TAG(Announce_CoreSeated, "Announce.CoreSeated");
	UE_DEFINE_GAMEPLAY_TAG(Announce_CorePurged, "Announce.CorePurged");
	UE_DEFINE_GAMEPLAY_TAG(Announce_CoreDropped, "Announce.CoreDropped");
	UE_DEFINE_GAMEPLAY_TAG(Announce_CorePickedUp, "Announce.CorePickedUp");
	UE_DEFINE_GAMEPLAY_TAG(Announce_TenSeconds, "Announce.TenSeconds");
	UE_DEFINE_GAMEPLAY_TAG(Announce_Halftime, "Announce.Halftime");
	UE_DEFINE_GAMEPLAY_TAG(Announce_MatchWon, "Announce.MatchWon");
	UE_DEFINE_GAMEPLAY_TAG(Announce_MatchLost, "Announce.MatchLost");
}
