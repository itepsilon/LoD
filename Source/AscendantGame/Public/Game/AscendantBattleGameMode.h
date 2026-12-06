#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AscendantBattleGameMode.generated.h"

class UBattleEncounterDefinition;
class ABattleDirector;

UCLASS(Config=Game)
class ASCENDANTGAME_API AAscendantBattleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAscendantBattleGameMode();

	UPROPERTY(EditAnywhere, Config, Category="Battle")
	TSoftObjectPtr<UBattleEncounterDefinition> DefaultEncounter;

	virtual void StartPlay() override;

	ABattleDirector* GetDirector() const;

private:
	UPROPERTY(Transient)
	TObjectPtr<ABattleDirector> Director;
};
