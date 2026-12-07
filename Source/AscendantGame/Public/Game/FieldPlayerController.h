#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Field/FieldSanctumLayout.h"
#include "Field/FieldThreatModel.h"
#include "InputActionValue.h"
#include "Templates/Function.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleOptionsModel.h"
#include "FieldPlayerController.generated.h"

class AFieldGuardianActor;
class AFieldHeroCharacter;
class AFieldReliquaryActor;
class AFieldShrineActor;
class UAscendantCampaignSubsystem;
class UBattleJuiceTheme;
class UFieldHUDWidget;
class UFieldInputConfig;
enum class EBattleSoundCue : uint8;

/**
 * Third-person exploration & modal PlayerController for L_SanctumApproach.
 * Drives Enhanced Input movement/camera/sprint/interact, Threat Sigil & Guardian polling,
 * 0.55 s battle-engage transition, and shared Camp/Options/Calibration modals.
 */
UCLASS()
class ASCENDANTGAME_API AFieldPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AFieldPlayerController();

	void HandleInteract();
	void OpenCampModal();
	void OpenOptionsModal();
	void HandleConfirm();
	void HandleBack();
	void OnNavigate(int32 InDeltaX, int32 InDeltaY);
	void SwitchCampTab(int32 InDelta);

	void HandleShrineInteract(AFieldShrineActor* InShrine);
	void HandleReliquaryInteract(AFieldReliquaryActor* InReliquary);
	void HandleGuardianInteract(AFieldGuardianActor* InGuardian);

	void SetTravelToBattleOverride(TFunction<void()> InOverride);

	const FFieldThreatModel& GetThreatModel() const { return ThreatModel; }
	UFieldHUDWidget* GetHUDWidget() const { return HUDWidget.Get(); }
	const FBattleCampModel& GetCampModel() const { return CampModel; }
	const FBattleOptionsModel& GetOptionsModel() const { return OptionsModel; }

	bool IsBattleTransitionActive() const { return bBattleTransitionActive; }
	bool IsCampModalOpen() const { return ActiveModal == EActiveModal::Camp; }
	bool IsOptionsModalOpen() const { return ActiveModal == EActiveModal::Options; }
	bool IsCalibrationModalOpen() const { return ActiveModal == EActiveModal::Calibration; }

	void AdvanceFieldSimulationForTesting(float InDeltaSeconds);
	void SyncArrivalFromGameMode();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void PlayerTick(float InDeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type InEndPlayReason) override;

private:
	enum class EActiveModal : uint8
	{
		None,
		Camp,
		Options,
		Calibration
	};

	static constexpr float BattleTransitionDurationSeconds = 0.55f;
	static constexpr float ArrivalFadeDurationSeconds = 0.35f;
	static constexpr double InteractRangeCm = 260.0;
	static constexpr double InteractMaxZDeltaCm = 240.0;
	static constexpr float StickLookYawRate = 55.0f;
	static constexpr float StickLookPitchRate = 40.0f;

	void EnsureInputConfig();
	void EnsureHUD();
	void UpdateMouseCursorForModalState();
	UAscendantCampaignSubsystem* GetCampaignSubsystem() const;
	AFieldHeroCharacter* GetFieldHero() const;
	const FFieldSanctumPlacement& ResolveLayout();

	void StepFieldWorld(float InDeltaSeconds);
	void TeleportControlledHero(const FVector& InLocation, float InYaw);
	void ApplyZoneAndResetThreat(const FVector& InLocation, float InThreatMeter, float InGraceSeconds);
	void SyncFieldHudAndHeroState();
	void SetWorldPausedForModalOrTransition(bool bInPaused);
	AActor* FindNearestInteractableActor(const FVector& InHeroLocation) const;

	void StartBattleEngageTransition(
		int32 InEncounterIndex,
		FName InGuardianId,
		bool bInIsMilestoneGuardian,
		const FVector& InPreBattleLocation,
		float InPreBattleYaw);
	void TravelToBattleLevel();

	void CloseCampModal();
	void RefreshCampModal();
	void ExecuteCampAction(const FBattleCampAction& InAction);
	void ApplyLoadedFieldStateAfterCampChange();

	void ApplyOptionsSettings();
	void CloseOptionsAndApply();
	void OnOptions();
	double CurrentClockSeconds() const;
	void PlayUISound(EBattleSoundCue InCue);

	void HandleCalibrationPulseCrossed(int32 InPulseIndex);
	void HandleCalibrationApplyClicked();
	void HandleOptionsIndexClicked(int32 InIndex);
	void HandleCampTabClicked(int32 InTabIndex);
	void HandleCampRowClicked(int32 InRowIndex);
	void HandleCampSubActionClicked(int32 InSubIndex);
	void HandleCampCloseClicked();

	void OnMove(const FInputActionValue& InValue);
	void OnLook(const FInputActionValue& InValue);
	void OnLookStick(const FInputActionValue& InValue);
	void OnSprintStarted();
	void OnSprintEnded();
	void OnInteractInput();
	void OnOpenCampInput();
	void OnOptionsInput();
	void OnConfirmInput();
	void OnCancelInput();
	void OnNavigateUp();
	void OnNavigateDown();
	void OnNavigateLeft();
	void OnNavigateRight();
	void OnCampPrevTab();
	void OnCampNextTab();

	UPROPERTY(Transient)
	TObjectPtr<UFieldInputConfig> InputConfig;

	UPROPERTY(Transient)
	TObjectPtr<UFieldHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleJuiceTheme> CachedJuiceTheme;

	TWeakObjectPtr<AActor> NearestInteractable;
	TFunction<void()> TravelToBattleOverride;

	FFieldSanctumPlacement FallbackLayout;
	bool bFallbackLayoutBuilt = false;

	FFieldThreatModel ThreatModel;
	FBattleCampModel CampModel;
	FBattleOptionsModel OptionsModel;
	EActiveModal ActiveModal = EActiveModal::None;

	bool bHasPrevHeroLocation = false;
	FVector PrevHeroLocation = FVector::ZeroVector;

	float ArrivalFadeRemainingSeconds = 0.0f;

	bool bBattleTransitionActive = false;
	bool bTransitionTravelTriggered = false;
	float TransitionElapsedSeconds = 0.0f;
	int32 PendingEncounterIndex = 0;
	FName PendingGuardianId;
	bool bPendingIsMilestoneGuardian = false;
	FVector PendingPreBattleLocation = FVector::ZeroVector;
	float PendingPreBattleYaw = 0.0f;

	uint64 LastModalInputFrame = MAX_uint64;
};
