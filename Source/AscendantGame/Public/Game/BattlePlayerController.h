#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BattleEvents.h"
#include "Battle/BattleFlow.h"
#include "Templates/Function.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCommandMenuModel.h"
#include "UI/BattleOptionsModel.h"
#include "BattlePlayerController.generated.h"

class ABattleDirector;
class UAscendantCampaignSubsystem;
class UBattleHUDWidget;
class UBattleInputConfig;
enum class EBattleSoundCue : uint8;

/**
 * Gamepad-first Enhanced Input battle controller.
 * Routes input across battle strikes, command/item/target menus, accessibility options, calibration, camp, and battle results.
 */
UCLASS()
class ASCENDANTGAME_API ABattlePlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ABattlePlayerController();

	ABattleDirector* GetDirector() const;
	UBattleHUDWidget* GetHUDWidget() const { return HUDWidget; }
	const FBattleCommandMenuModel& GetMenuModel() const { return MenuModel; }
	const FBattleOptionsModel& GetOptionsModel() const { return OptionsModel; }
	const FBattleCampModel& GetCampModel() const { return CampModel; }
	int32 GetSelectedResultsButton() const { return SelectedResultsButton; }

	/** UI click paths and logical controller actions (also bound to Enhanced Input). */
	void HandleMenuIndexClicked(int32 Index);
	void HandleConfirm();
	void HandleBack();
	void OnStrike();
	void OnMouseStrike();
	void OnNavigate(int32 DeltaX, int32 DeltaY);
	void OnOptions();
	void SwitchCampTab(int32 Delta);
	void SetTravelToFieldOverride(TFunction<void()> InOverride);

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMenuChanged();

private:
	enum class EActiveModal : uint8
	{
		None,
		Options,
		Calibration,
		Results,
		Camp
	};

	void EnsureInputConfig();
	void EnsureHUD();
	ABattleDirector* ResolveAndBindDirector();
	void UnbindDirector();
	UAscendantCampaignSubsystem* GetCampaignSubsystem() const;
	bool IsCampaignResultsActive(const ABattleDirector* ActiveDirector) const;
	bool IsFieldEncounterActive() const;
	void TravelToFieldLevel();
	void ShowOptionsModalInHUD();

	void OpenOptionsModal();
	void ApplyOptionsSettings();
	void CloseOptionsAndApply();
	void OpenCampModal();
	void CloseCampModal();
	void RefreshCampModal();
	void ExecuteCampAction(const FBattleCampAction& Action);
	void ShowResultsForCurrentBattle();
	double CurrentClockSeconds() const;

	void PlayUISound(EBattleSoundCue InCue);
	void SyncLiveAudioOptions();
	void HandleCalibrationPulseCrossed(int32 InPulseIndex);

	void HandleOptionsIndexClicked(int32 Index);
	void HandleResultsIndexClicked(int32 Index);
	void HandleCampTabClicked(int32 TabIndex);
	void HandleCampRowClicked(int32 RowIndex);
	void HandleCampSubActionClicked(int32 SubIndex);
	void HandleCampCloseClicked();
	void HandlePresentEvent(const FBattleEvent& Event, bool bLive);

	void OnNavigateUp();
	void OnNavigateDown();
	void OnNavigateLeft();
	void OnNavigateRight();
	void OnCampPrevTab();
	void OnCampNextTab();
	void HandleFlowStateChanged(EBattleFlowState NewState);

	UPROPERTY(Transient)
	TObjectPtr<UBattleInputConfig> InputConfig;

	UPROPERTY(Transient)
	TObjectPtr<UBattleHUDWidget> HUDWidget;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle FlowStateChangedHandle;
	FDelegateHandle PresentEventHandle;
	TFunction<void()> TravelToFieldOverride;

	FBattleCommandMenuModel MenuModel;
	FBattleOptionsModel OptionsModel;
	FBattleCampModel CampModel;
	EActiveModal ActiveModal = EActiveModal::None;
	bool bCampStateMutatedWhileOpen = false;
	bool bCampReplacedCampaignWhileOpen = false;
	bool bCampOpenedFromFieldEncounter = false;
	int32 CachedVictoryXP = 0;
	int32 SelectedResultsButton = 0;
};
