#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleOptionsModel.h"
#include "BattleOptionsWidget.generated.h"

class UTextBlock;

/**
 * Modal options dialog (Timing Assist, Auto-Strike, Audio Beat Guide, Ascension Cinematics, Music Volume, SFX Volume, Latency Offset, Calibrate, Close).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleOptionsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowModel(const FBattleOptionsModel& Model);

	FOnBattleMenuIndexClicked OnIndexClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 NumOptionRows = 9;

	struct FOptionRowWidgets
	{
		TObjectPtr<UBattleClickButton> Button;
		TObjectPtr<UBattleShapeMarkerWidget> CursorMarker;
		TObjectPtr<UTextBlock> LabelText;
		TObjectPtr<UTextBlock> ValueText;
	};

	void HandleRowClicked(int32 RowIndex);

	TArray<FOptionRowWidgets> OptionRows;
};
