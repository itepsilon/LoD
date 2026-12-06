#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleEvents.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleCommandMenuModel.h"
#include "BattleHUDWidget.generated.h"

class ABattleDirector;
class UBattleCombatantStatusWidget;
class UBattleCommandMenuWidget;
class UBattleTurnOrderWidget;
class UOverlay;
class UVerticalBox;

/**
 * Root C++-constructed UMG HUD for battles.
 * Hosts status panels, turn-order strip, command menu, and named overlay slots for prompts, popups, and modals.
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

	/** Named slots filled by later tasks. */
	UOverlay* GetPromptLayer() const { return PromptLayer; }
	UOverlay* GetPopupLayer() const { return PopupLayer; }
	UOverlay* GetModalLayer() const { return ModalLayer; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;

private:
	static constexpr int32 MaxCombatantsPerSide = 6;

	void UnbindDirector();
	void HandlePresentEvent(const FBattleEvent& Event, bool bLive);
	void HandleFlowStateChanged(EBattleFlowState NewState);
	FText ResolveCombatantName(int32 CombatantIndex) const;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle PresentEventHandle;
	FDelegateHandle FlowStateHandle;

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
	TObjectPtr<UOverlay> PromptLayer;

	UPROPERTY(Transient)
	TObjectPtr<UOverlay> ModalLayer;
};
