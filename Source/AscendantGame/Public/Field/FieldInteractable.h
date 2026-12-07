#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "FieldInteractable.generated.h"

class AFieldPlayerController;

UINTERFACE(MinimalAPI)
class UFieldInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Common interaction contract for 3D field world interactables (Shrines, Reliquaries, Guardians).
 */
class ASCENDANTGAME_API IFieldInteractable
{
	GENERATED_BODY()

public:
	virtual FText GetInteractPrompt() const = 0;
	virtual bool CanInteract() const = 0;
	virtual FVector GetInteractLocation() const = 0;
	virtual void ExecuteInteract(AFieldPlayerController* InController) = 0;
};
