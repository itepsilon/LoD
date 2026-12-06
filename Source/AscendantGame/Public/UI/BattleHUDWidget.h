#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleEvents.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleCommandMenuModel.h"
#include "BattleHUDWidget.generated.h"

class ABattleDirector;
class UBattleChainRingWidget;
class UBattleCombatantStatusWidget;
class UBattleCommandMenuWidget;
class UBattleDialWidget;
class UBattlePopupLayerWidget;
class UBattleTurnOrderWidget;
class UOverlay;
class UVerticalBox;

/**
 * Root C++-constructed UMG HUD for battles.
 * Hosts status panels, turn-order strip, command menu, strike ring/dial prompts, popups, and modal slot.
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

	UBattleCommandMenuWidget* GetCommandMenu() const { return CommandMenu; }

	/** Named slots filled by tasks. */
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
	void HandlePresentEvent(const FBattleEvent& Event, bool bLive);
	void HandleFlowStateChanged(EBattleFlowState NewState);
	void UpdateStrikePrompts();
	void SpawnPopupForEvent(const FBattleEvent& Event);
	FVector CombatantFocusLocation(int32 CombatantIndex, double ZOffset = 0.0) const;
	FText ResolveCombatantName(int32 CombatantIndex) const;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle PresentEventHandle;
	FDelegateHandle FlowStateHandle;
	int32 CurrentDialHits = 0;
	int32 CurrentDialMaxPresses = 0;

	UPROPERTY(Transient)
	TObjectPtr<UBattleTurnOrderWidget> TurnOrderWidget;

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
	TObjectPtr<UOverlay> ModalLayer;
};
