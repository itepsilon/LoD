#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "InputCoreTypes.h"
#include "AscendantInputSettings.generated.h"

/**
 * Configurable key lists for battle input actions.
 * Editable in Project Settings -> Game -> Ascendant Battle Input and persisted in Config/DefaultInput.ini.
 */
UCLASS(Config=Input, defaultconfig, meta=(DisplayName="Ascendant Battle Input"))
class ASCENDANTGAME_API UAscendantInputSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UAscendantInputSettings();

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> StrikeKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> ConfirmKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> CancelKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> NavigateUpKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> NavigateDownKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> NavigateLeftKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> NavigateRightKeys;

	UPROPERTY(Config, EditAnywhere, Category="Battle")
	TArray<FKey> OptionsKeys;
};
