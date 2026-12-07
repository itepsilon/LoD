#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Battle/BattleEventPacing.h"
#include "Battle/BattleFlow.h"
#include "BattleProgression.h"
#include "Cinematics/BattleCinematicPlayer.h"
#include "BattleDirector.generated.h"

class UAscendantCampaignSubsystem;
class UBattleEncounterDefinition;
class ABattleArena;
class ABattleCombatantActor;
class ABattleCameraRig;
class UBattleAudioPlayer;
class UBattleVfxPlayer;

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnBattlePresentEvent, const FBattleEvent& /*Event*/, bool /*bLive*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnBattleFlowStateChanged, EBattleFlowState);

UCLASS()
class ASCENDANTGAME_API ABattleDirector : public AActor
{
	GENERATED_BODY()

public:
	ABattleDirector();

	UPROPERTY(EditAnywhere, Category="Battle")
	TObjectPtr<UBattleEncounterDefinition> Encounter;

	UPROPERTY(EditAnywhere, Category="Battle")
	FBattleEventPacing Pacing;

	/** Picks commands automatically (Ascend when ready, else Attack first living enemy) and forces Auto-Strike. */
	UPROPERTY(EditAnywhere, Category="Battle")
	bool bAutoPlay = false;

	/** Allows Ascension Sequencer cinematics even when bAutoPlay is true (used by verification tests). */
	UPROPERTY(EditAnywhere, Category="Cinematics")
	bool bAllowCinematicsInAutoPlay = false;

	/** When true, pulls active encounter, scaled hero stats, HP/Spirit, and pouch from UAscendantCampaignSubsystem and records Victory progression. */
	UPROPERTY(EditAnywhere, Category="Campaign")
	bool bUseCampaignState = false;

	/** >= 0 overrides the encounter seed. */
	UPROPERTY(EditAnywhere, Category="Battle")
	int32 SeedOverride = INDEX_NONE;

	UPROPERTY(EditAnywhere, Category="Feel")
	float HitStopPerfect = 0.08f;

	UPROPERTY(EditAnywhere, Category="Feel")
	float HitStopGood = 0.05f;

	UPROPERTY(EditAnywhere, Category="Feel")
	float ShakeLight = 4.0f;

	UPROPERTY(EditAnywhere, Category="Feel")
	float ShakeHeavy = 10.0f;

	/** Builds the setup (user settings + seed), spawns arena (reuses one in level), combatants and camera rig, begins the flow. Logs errors and returns false on failure. */
	bool StartBattle();
	void RestartBattle();
	ECommandResult SubmitCommand(EBattleCommand Command, int32 TargetIndex = INDEX_NONE);
	ECommandResult SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex = INDEX_NONE);
	ECommandResult SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE);
	bool LaunchCampaignEncounter(int32 InEncounterIndex);
	const FVictorySummary& GetLastVictorySummary() const { return LastVictorySummary; }
	bool HasCampaignVictorySummary() const { return bHasCampaignVictorySummary; }
	FText GetItemDisplayName(FName InItemId) const;
	FText GetSpellDisplayName(FName InSpellId) const;
	void StrikePressed();
	void StrikePressedAt(double PressSeconds);
	/** Saves nothing; forwards to the flow (core validates). */
	ECommandResult ApplyAccessibility(float LatencyOffsetMs, bool bTimingAssist, bool bAutoStrike);
	double GetNow() const;
	void SetTimeSource(TFunction<double()> InTimeSource);
	EBattleFlowState GetFlowState() const;
	const FBattleFlow& GetFlow() const;
	const FBattleSimulation& GetSimulation() const;
	ABattleCombatantActor* GetCombatantActor(int32 CombatantIndex) const;
	ABattleCameraRig* GetCameraRig() const;
	ABattleArena* GetArena() const { return Arena; }
	UBattleAudioPlayer* GetAudioPlayer() const { return AudioPlayer; }
	UBattleVfxPlayer* GetVfxPlayer() const { return VfxPlayer; }
	UBattleCinematicPlayer* GetCinematicPlayer() const { return CinematicPlayer; }
	bool IsCinematicActive() const;
	void SkipActiveCinematic();
	void RefreshAudioSettings();
	FText GetCombatantName(int32 CombatantIndex) const;
	int32 AcquirePresentationHold();
	void ReleasePresentationHold(int32 HoldId);
	void NotifyAscendPresentationFinished();

	FOnBattlePresentEvent OnPresentEvent;
	FOnBattleFlowStateChanged OnFlowStateChanged;
	FOnBattleCinematicStateChanged OnCinematicStateChanged;

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPendingHold
	{
		int32 HoldId = INDEX_NONE;
		float RemainingSeconds = 0.0f;
	};

	struct FPendingStrikeReturn
	{
		int32 CombatantIndex = INDEX_NONE;
		float DelayRemaining = 0.0f;
		float ReturnDuration = 0.3f;
		bool bResetCameraToOverview = true;
	};

	bool StartBattleInternal(bool bForceFreshSeed);
	void EnsureFlowBound();
	void SpawnOrReuseStage();
	void SpawnCombatantActors();
	void HandleFlowEvent(const FBattleEvent& Event, bool bLive);
	void HandleFlowStateChanged(EBattleFlowState NewState);
	void HandleCinematicStateChanged(bool bInActive);
	void RefreshArenaAscensionMood();
	void RunAutoPlayStep();
	UAscendantCampaignSubsystem* GetCampaignSubsystem() const;
	FVector GetArenaCenterLocation() const;
	FVector GetSideCenterLocation(EBattleSide Side) const;
	FVector GetOpposingSideCenterLocation(EBattleSide Side) const;

	FBattleFlow Flow;
	bool bFlowBound = false;
	bool bPendingCounterAnimRetaliation = false;
	bool bHasCampaignVictorySummary = false;
	int32 LastSeed = 0;
	int32 LastAscendedCombatantIndex = INDEX_NONE;
	FVictorySummary LastVictorySummary;
	TFunction<double()> TimeSource;

	UPROPERTY(Transient)
	TObjectPtr<ABattleArena> Arena;

	UPROPERTY(Transient)
	TObjectPtr<ABattleCameraRig> CameraRig;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ABattleCombatantActor>> CombatantActors;

	UPROPERTY(Transient)
	TObjectPtr<UBattleAudioPlayer> AudioPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UBattleVfxPlayer> VfxPlayer;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCinematicPlayer> CinematicPlayer;

	TArray<FText> CombatantNames;
	TArray<FPendingHold> PendingHolds;
	TOptional<FPendingStrikeReturn> PendingStrikeReturn;
};
