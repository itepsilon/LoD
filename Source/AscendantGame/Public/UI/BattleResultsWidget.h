#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "BattleResultsWidget.generated.h"

class UTextBlock;

/**
 * Victory / Defeat modal card with XP summary and Play Again / Retry action.
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleResultsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowVictory(int32 TotalXP);
	void ShowDefeat();

	FOnBattleMenuIndexClicked OnIndexClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	void HandleRestartClicked(int32 ButtonIndex);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> XPLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> RestartButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RestartLabel;
};
