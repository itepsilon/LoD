#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleEvents.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleCommandMenuModel.h"
#include "UI/BattleOptionsModel.h"
#include "BattleHUDWidget.generated.h"

class ABattleDirector;
class FBattleCampModel;
class UAscendantCampaignSubsystem;
class UBattleBossBannerWidget;
class UBattleCalibrationWidget;
class UBattleCampWidget;
class UBattleChainRingWidget;
class UBattleCombatantStatusWidget;
class UBattleCommandMenuWidget;
class UBattleDialWidget;
class UBattleOptionsWidget;
class UBattlePopupLayerWidget;
class UBattleResultsWidget;
class UBattleTurnOrderWidget;
class UBorder;
class UCampaignDefinition;
class UCanvasPanel;
class UOverlay;
class UTextBlock;
class UVerticalBox;
struct FVictorySummary;

/**
 * Root C++-constructed UMG HUD for battles.
 * Hosts status panels, turn-order strip, command menu, strike ring/dial prompts, popups, and modal dialogs.
 */
UCLASS()
class ASCENDANTGAME_API UBattleHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void BindDirector(ABattleDirector* InDirector);
	void ShowCommandMenu(const FBattleCommandMenuModel& Model);
	void HideCommandMenu();
	void RefreshAll();

	void ShowResults(bool bVictory, int32 TotalXP);
	void ShowCampaignResults(
		bool bVictory,
		const FVictorySummary& InSummary,
		const UCampaignDefinition* InCampaignDef,
		bool bInHasNextEncounter,
		int32 InSelectedButton = 0,
		bool bInReturnToField = false);
	void ShowOptions(const FBattleOptionsModel& Model, bool bInFieldEncounter = false);
	void ShowCalibration(double NowSeconds);
	void ShowCamp(const FBattleCampModel& Model, const UAscendantCampaignSubsystem& Subsystem);
	void HideCamp();
	void CloseModal();
	void SetCinematicMode(bool bInActive);
	void StartArrivalFadeIn(float DurationSeconds = 0.35f);
	void SetTransitionOverlay(const FLinearColor& InColor, float InAlpha);
	void AdvanceArrivalFade(float InDeltaTime);
	bool IsLetterboxVisible() const { return bCinematicModeActive; }
	float GetTransitionOverlayAlpha() const { return TransitionOverlayAlpha; }
	UBorder* GetTransitionOverlay() const { return TransitionOverlay.Get(); }

	UBattleCommandMenuWidget* GetCommandMenu() const { return CommandMenu; }
	UBattleOptionsWidget* GetOptionsWidget() const { return OptionsWidget; }
	UBattleCalibrationWidget* GetCalibrationWidget() const { return CalibrationWidget; }
	UBattleResultsWidget* GetResultsWidget() const { return ResultsWidget; }
	UBattleCampWidget* GetCampWidget() const { return CampWidget; }
	UBattlePopupLayerWidget* GetPopupLayerWidget() const { return PopupLayerWidget.Get(); }
	UBattleBossBannerWidget* GetBossBannerWidget() const { return BossBannerWidget.Get(); }
	UBattleCombatantStatusWidget* GetPartyRowWidget(int32 Index) const { return PartyRows.IsValidIndex(Index) ? PartyRows[Index].Get() : nullptr; }
	UBattleCombatantStatusWidget* GetEnemyRowWidget(int32 Index) const { return EnemyRows.IsValidIndex(Index) ? EnemyRows[Index].Get() : nullptr; }

	UOverlay* GetPromptLayer() const { return PromptLayer; }
	UOverlay* GetPopupLayer() const { return PopupLayer; }
	UOverlay* GetModalLayer() const { return ModalLayer; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

private:
	static constexpr int32 MaxCombatantsPerSide = 6;

	void UnbindDirector();
	void CollapseModalWidgets();
	void ApplyTransitionOverlayVisual();
	void HandlePresentEvent(const FBattleEvent& Event, bool bLive);
	void HandleFlowStateChanged(EBattleFlowState NewState);
	void UpdateStrikePrompts();
	void SyncInitialMP(bool bUseLiveMP);
	void SyncInitialBossPresentation(bool bUseLiveState);
	void RefreshBossBannerPresentation();
	void SpawnPopupForEvent(const FBattleEvent& Event);
	FVector CombatantFocusLocation(int32 CombatantIndex, double ZOffset = 0.0) const;
	FText ResolveCombatantName(int32 CombatantIndex) const;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle PresentEventHandle;
	FDelegateHandle FlowStateHandle;
	FDelegateHandle CinematicStateHandle;
	int32 CurrentDialHits = 0;
	int32 CurrentDialMaxPresses = 0;
	TArray<int32> LastKnownMP;
	int32 PresentedBossIndex = INDEX_NONE;
	int32 PresentedBossPhase = 1;
	EBattleElement PresentedBossElement = EBattleElement::None;
	int32 PresentedBossHP = 0;
	int32 PresentedBossMaxHP = 1;
	bool bPresentedBossWindup = false;
	bool bBossPresentationSynced = false;
	bool bCinematicModeActive = false;
	float ArrivalFadeDurationSeconds = 0.0f;
	float ArrivalFadeRemainingSeconds = 0.0f;
	float TransitionOverlayAlpha = 0.0f;
	FLinearColor TransitionOverlayColor = FLinearColor(1.0f, 0.96f, 0.86f, 1.0f);

	UPROPERTY(Transient)
	TObjectPtr<UBattleTurnOrderWidget> TurnOrderWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleBossBannerWidget> BossBannerWidget;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> PartyStatusBox;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> EnemyStatusBox;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleCombatantStatusWidget>> PartyRows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleCombatantStatusWidget>> EnemyRows;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCommandMenuWidget> CommandMenu;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> PopupLayer;

	UPROPERTY(Transient)
	TObjectPtr<UBattlePopupLayerWidget> PopupLayerWidget;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> PromptLayer;

	UPROPERTY(Transient)
	TObjectPtr<UBattleChainRingWidget> ChainRingWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleDialWidget> DialWidget;

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> LetterboxLayer;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LetterboxTopBar;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> LetterboxBottomBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LetterboxSkipHintText;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> ModalLayer;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ModalBackdrop;

	UPROPERTY(Transient)
	TObjectPtr<UBattleOptionsWidget> OptionsWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCalibrationWidget> CalibrationWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleResultsWidget> ResultsWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCampWidget> CampWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> TransitionOverlay;
};
