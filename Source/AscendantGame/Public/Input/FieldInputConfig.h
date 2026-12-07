#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "FieldInputConfig.generated.h"

class UAscendantInputSettings;
class UInputAction;
class UInputMappingContext;

/**
 * Runtime-constructed Enhanced Input actions and mapping context for 3D field exploration and field modals.
 */
UCLASS()
class ASCENDANTGAME_API UFieldInputConfig : public UObject
{
	GENERATED_BODY()

public:
	/** Builds movement/look/exploration/modal UInputActions and mapping context from UAscendantInputSettings. */
	static UFieldInputConfig* Create(UObject* InOuter, const UAscendantInputSettings& InSettings);

	UPROPERTY()
	TObjectPtr<UInputAction> Move;

	UPROPERTY()
	TObjectPtr<UInputAction> Look;

	UPROPERTY()
	TObjectPtr<UInputAction> LookStick;

	UPROPERTY()
	TObjectPtr<UInputAction> Sprint;

	UPROPERTY()
	TObjectPtr<UInputAction> Interact;

	UPROPERTY()
	TObjectPtr<UInputAction> OpenCamp;

	UPROPERTY()
	TObjectPtr<UInputAction> OpenOptions;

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
	TObjectPtr<UInputMappingContext> Context;
};
