#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"
#include "TacInputConfig.generated.h"

class UInputAction;
class UInputMappingContext;

USTRUCT(BlueprintType)
struct FTacInputActionEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (Categories = "Input"))
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputAction> Action;
};

/** How a digital key feeds a 2D axis. */
UENUM(BlueprintType)
enum class ETacKeyAxis : uint8
{
	None,
	PositiveX,
	NegativeX,
	PositiveY,
	NegativeY
};

/** One row of the key binding screen. */
USTRUCT(BlueprintType)
struct FTacKeyBinding
{
	GENERATED_BODY()

	/** Stable identifier used to store the player's override. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FName BindingName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input", meta = (Categories = "Input"))
	FGameplayTag ActionTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	FKey DefaultKey;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	ETacKeyAxis Axis = ETacKeyAxis::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	bool bRebindable = true;
};

/** Maps gameplay tags to Input Actions and describes the default keys. The mapping context is built from it at runtime. */
UCLASS(BlueprintType)
class FPSGAME_API UTacInputConfig : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TArray<FTacInputActionEntry> Actions;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Input")
	TArray<FTacKeyBinding> Bindings;

	const UInputAction* FindAction(const FGameplayTag& Tag) const;

	/** Creates a transient mapping context with the player's key overrides applied. */
	UInputMappingContext* BuildMappingContext(UObject* Outer, const TMap<FName, FKey>& Overrides) const;
};
