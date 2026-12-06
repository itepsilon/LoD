#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleHudViewModel.h"
#include "BattleCombatantStatusWidget.generated.h"

class UBattleShapeMarkerWidget;
class UBorder;
class UHorizontalBox;
class UProgressBar;
class UTextBlock;

/**
 * Displays one party or enemy combatant row (name, HP bar + value, Party Spirit bar + value, and state badges).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleCombatantStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetRow(const FBattleStatusRow& Row);

protected:
	virtual void NativeOnInitialized() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> ActiveMarker;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> SideMarker;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AscendedBadge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DefendingBadge;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HPValueText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SpiritRow;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> SpiritBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpiritValueText;
};
