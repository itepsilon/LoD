#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Field/FieldSanctumLayout.h"
#include "AscendantFieldGameMode.generated.h"

class AFieldGuardianActor;
class AFieldReliquaryActor;
class AFieldSanctumStage;
class AFieldShrineActor;

/**
 * GameMode for 3D Sanctum Approach exploration (L_SanctumApproach).
 * Builds the modular Astral Sanctum stage, Rest Shrine, Reliquaries, and Milestone Guardians unless ?NoField is present.
 */
UCLASS(Config=Game)
class ASCENDANTGAME_API AAscendantFieldGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAscendantFieldGameMode();

	virtual void StartPlay() override;
	virtual void RestartPlayer(AController* NewPlayer) override;

	AFieldSanctumStage* GetStage() const { return Stage.Get(); }
	AFieldShrineActor* GetShrine() const { return Shrine.Get(); }
	const TArray<TObjectPtr<AFieldReliquaryActor>>& GetReliquaries() const { return Reliquaries; }
	const TArray<TObjectPtr<AFieldGuardianActor>>& GetGuardians() const { return Guardians; }
	const FFieldSanctumPlacement& GetLayout() const { return Layout; }
	const FVector& GetInitialSpawnLocation() const { return InitialSpawnLocation; }

	void RefreshWorldActorsFromCampaign();
	bool ConsumeInitialArrivalState(float& OutThreatMeter, float& OutGraceSeconds, bool& bOutArrivalFadeIn);

private:
	FFieldSanctumPlacement Layout;

	UPROPERTY(Transient)
	TObjectPtr<AFieldSanctumStage> Stage;

	UPROPERTY(Transient)
	TObjectPtr<AFieldShrineActor> Shrine;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFieldReliquaryActor>> Reliquaries;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AFieldGuardianActor>> Guardians;

	FVector InitialSpawnLocation = FVector::ZeroVector;
	float InitialSpawnYaw = 0.0f;
	float InitialThreatMeter = 0.0f;
	float InitialGraceSeconds = 0.0f;
	bool bPendingArrivalFadeIn = false;
	bool bHasUnconsumedArrivalState = false;
};
