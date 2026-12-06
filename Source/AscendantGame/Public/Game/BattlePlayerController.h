#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Battle/BattleFlow.h"
#include "UI/BattleCommandMenuModel.h"
#include "BattlePlayerController.generated.h"

class ABattleDirector;
class UBattleHUDWidget;
class UBattleInputConfig;

/**
 * Gamepad-first Enhanced Input battle controller.
 * Keeps Slate widget focus unset so keyboard/gamepad actions always route deterministically through Enhanced Input.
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

	/** UI click paths (also used by gamepad/keyboard handlers). */
	void HandleMenuIndexClicked(int32 Index);
	void HandleConfirm();
	void HandleBack();

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	virtual void PlayerTick(float DeltaTime) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnMenuChanged();

private:
	void EnsureInputConfig();
	void EnsureHUD();
	ABattleDirector* ResolveAndBindDirector();
	void UnbindDirector();

	void OnStrike();
	void OnNavigate(int32 DeltaX, int32 DeltaY);
	void OnNavigateUp();
	void OnNavigateDown();
	void OnNavigateLeft();
	void OnNavigateRight();
	void OnOptions();
	void HandleFlowStateChanged(EBattleFlowState NewState);

	UPROPERTY(Transient)
	TObjectPtr<UBattleInputConfig> InputConfig;

	UPROPERTY(Transient)
	TObjectPtr<UBattleHUDWidget> HUDWidget;

	TWeakObjectPtr<ABattleDirector> BoundDirector;
	FDelegateHandle FlowStateChangedHandle;
	FBattleCommandMenuModel MenuModel;
};
