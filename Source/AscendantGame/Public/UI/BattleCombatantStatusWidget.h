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
 * Displays one party or enemy combatant row (name, element badge, HP/MP/SP bars, state badges, and status chips).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleCombatantStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetRow(const FBattleStatusRow& Row);

	FText GetMPText() const;
	FText GetElementBadgeText() const;
	int32 GetVisibleStatusChipCount() const;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 MaxStatusChips = 4;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> CardBorder;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> ActiveMarker;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> SideMarker;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ElementBadge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> AscendedBadge;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DefendingBadge;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HPValueText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> MPRow;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> MPBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MPValueText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> SpiritRow;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> SpiritBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SpiritValueText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> StatusChipsBox;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> StatusChips;
};
