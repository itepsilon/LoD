#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "BattleEvents.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleCommandMenuModel.h"
#include "UI/BattleOptionsModel.h"
#include "BattlePlayerController.generated.h"

class ABattleDirector;
class UBattleHUDWidget;
class UBattleInputConfig;
enum class EBattleSoundCue : uint8;

/**
 * Gamepad-first Enhanced Input battle controller.
 * Routes input across battle strikes, command/target menus, accessibility options, latency calibration, and battle results.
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

	/** UI click paths and logical controller actions (also bound to Enhanced Input). */
	void HandleMenuIndexClicked(int32 Index);
	void HandleConfirm();
	void HandleBack();
	void OnStrike();
	void OnNavigate(int32 DeltaX, int32 DeltaY);
	void OnOptions();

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
		Results
	};

	void EnsureInputConfig();
	void EnsureHUD();
	ABattleDirector* ResolveAndBindDirector();
	void UnbindDirector();

	void OpenOptionsModal();
	void CloseOptionsAndApply();
	void ShowResultsForCurrentBattle();
	double CurrentClockSeconds() const;

	void PlayUISound(EBattleSoundCue InCue);
	void SyncLiveAudioOptions();
	void HandleCalibrationPulseCrossed(int32 InPulseIndex);

	void HandleOptionsIndexClicked(int32 Index);
	void HandleResultsIndexClicked(int32 Index);
	void HandlePresentEvent(const FBattleEvent& Event, bool bLive);

	void OnNavigateUp();
	void OnNavigateDown();
	void OnNavigateLeft();
	void OnNavigateRight();
	void HandleFlowStateChanged(EBattleFlowState NewState);

	UPROPERTY(Transient)
	TObjectPtr<UBattleInputConfig> InputConfig;

	UPROPERTY(Transient)
	TObjectPtr<UBattleHUDWidget> HUDWidget;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle FlowStateChangedHandle;
	FDelegateHandle PresentEventHandle;

	FBattleCommandMenuModel MenuModel;
	FBattleOptionsModel OptionsModel;
	EActiveModal ActiveModal = EActiveModal::None;
	int32 CachedVictoryXP = 0;
};
