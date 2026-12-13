#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Field/SelesVillageLayout.h"
#include "SelesFieldGameMode.generated.h"

class ASelesVillageStage;

/**
 * GameMode for 3D Seles Village Raid Aftermath exploration (L_SelesVillage).
 * Builds/reuses ASelesVillageStage from FSelesVillageLayout and spawns Dart on the SE arrival trail facing NW.
 */
UCLASS()
class ASCENDANTGAME_API ASelesFieldGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASelesFieldGameMode();

	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	ASelesVillageStage* GetStage() const { return Stage.Get(); }

private:
	UPROPERTY(Transient)
	TObjectPtr<ASelesVillageStage> Stage;

	FSelesVillagePlacement Layout;
};
