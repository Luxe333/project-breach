#include "Data/TacInputConfig.h"

#include "EnhancedActionKeyMapping.h"
#include "FPSgame.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

const UInputAction* UTacInputConfig::FindAction(const FGameplayTag& Tag) const
{
	const FTacInputActionEntry* Entry = Actions.FindByPredicate(
		[&Tag](const FTacInputActionEntry& Candidate) { return Candidate.Tag == Tag; });
	return Entry ? Entry->Action : nullptr;
}

UInputMappingContext* UTacInputConfig::BuildMappingContext(UObject* Outer, const TMap<FName, FKey>& Overrides) const
{
	UInputMappingContext* Context = NewObject<UInputMappingContext>(Outer, NAME_None, RF_Transient);

	for (const FTacKeyBinding& Binding : Bindings)
	{
		const UInputAction* Action = FindAction(Binding.ActionTag);
		if (!Action)
		{
			UE_LOG(LogTac, Warning, TEXT("Key binding %s refers to missing action %s"), *Binding.BindingName.ToString(), *Binding.ActionTag.ToString());
			continue;
		}

		const FKey* Override = Binding.bRebindable ? Overrides.Find(Binding.BindingName) : nullptr;
		const FKey Key = Override ? *Override : Binding.DefaultKey;
		if (!Key.IsValid())
		{
			continue;	// Deliberately unbound by the player.
		}

		FEnhancedActionKeyMapping& Mapping = Context->MapKey(Action, Key);
		const bool bVertical = Binding.Axis == ETacKeyAxis::PositiveY || Binding.Axis == ETacKeyAxis::NegativeY;
		const bool bNegative = Binding.Axis == ETacKeyAxis::NegativeX || Binding.Axis == ETacKeyAxis::NegativeY;
		if (bNegative)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
		if (bVertical)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
	}
	return Context;
}
