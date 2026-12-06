#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "BattleInputConfig.generated.h"

class UAscendantInputSettings;
class UInputAction;
class UInputMappingContext;

/**
 * Runtime-constructed Enhanced Input actions and mapping context built from UAscendantInputSettings.
 */
UCLASS()
class ASCENDANTGAME_API UBattleInputConfig : public UObject
{
	GENERATED_BODY()

public:
	/** Builds boolean UInputActions (Pressed trigger) and one mapping context from the settings. */
	static UBattleInputConfig* Create(UObject* Outer, const UAscendantInputSettings& Settings);

	UPROPERTY()
	TObjectPtr<UInputAction> Strike;

	UPROPERTY()
	TObjectPtr<UInputAction> Confirm;

	UPROPERTY()
	TObjectPtr<UInputAction> Cancel;

	UPROPERTY()
	TObjectPtr<UInputAction> NavigateUp;

	UPROPERTY()
	TObjectPtr<UInputAction> NavigateDown;

	UPROPERTY()
	TObjectPtr<UInputAction> NavigateLeft;

	UPROPERTY()
	TObjectPtr<UInputAction> NavigateRight;

	UPROPERTY()
	TObjectPtr<UInputAction> Options;

	UPROPERTY()
	TObjectPtr<UInputMappingContext> Context;
};
