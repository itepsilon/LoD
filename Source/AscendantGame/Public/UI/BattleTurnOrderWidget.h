#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleHudViewModel.h"
#include "BattleTurnOrderWidget.generated.h"

class UBattleShapeMarkerWidget;
class UBorder;
class UHorizontalBox;
class UTextBlock;

/**
 * Horizontal turn-order strip showing the upcoming 8 turns.
 * Party entries use a square chip marker; enemy entries use a diamond marker (shape + color).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleTurnOrderWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetEntries(const TArray<FBattleTurnEntry>& Entries);

protected:
	virtual void NativeOnInitialized() override;

private:
	struct FTurnChipWidgets
	{
		TObjectPtr<UBorder> ChipBorder;
		TObjectPtr<UBattleShapeMarkerWidget> Marker;
		TObjectPtr<UTextBlock> NameLabel;
	};

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> StripBox;

	TArray<FTurnChipWidgets> Chips;
};
