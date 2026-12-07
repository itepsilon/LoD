#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleOptionsModel.h"
#include "BattleOptionsWidget.generated.h"

class UTextBlock;

USTRUCT()
struct FBattleOptionRowWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> Button;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> CursorMarker;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LabelText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ValueText;
};

/**
 * Modal options dialog (Timing Assist, Auto-Strike, Audio Beat Guide, Ascension Cinematics, Music Volume, SFX Volume, Latency Offset, Calibrate, Retreat to Camp, Close).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleOptionsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowModel(const FBattleOptionsModel& Model, bool bInFieldEncounter = false);

	FOnBattleMenuIndexClicked OnIndexClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 NumOptionRows = 10;

	void HandleRowClicked(int32 RowIndex);

	UPROPERTY(Transient)
	TArray<FBattleOptionRowWidgets> OptionRows;
};
