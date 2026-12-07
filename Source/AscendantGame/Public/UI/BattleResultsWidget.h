#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleCommandMenuWidget.h"
#include "BattleResultsWidget.generated.h"

class UCampaignDefinition;
class UTextBlock;
struct FVictorySummary;

/**
 * Victory / Defeat modal card with XP summary, campaign progression summary, and multi-button actions.
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleResultsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowVictory(int32 TotalXP);
	void ShowDefeat();
	void ShowCampaignVictory(
		const FVictorySummary& InSummary,
		const UCampaignDefinition* InCampaignDef,
		bool bInHasNextEncounter,
		int32 InSelectedButton = 0,
		bool bInReturnToField = false);
	void ShowCampaignDefeat(int32 InSelectedButton = 0, bool bInReturnToField = false);

	void MoveSelection(int32 Delta);
	bool SelectButtonIndex(int32 ButtonIndex);
	int32 GetSelectedActionIndex() const { return SelectedActionIndex; }
	FText GetTitleText() const;
	FText GetDetailsText() const;

	FOnBattleMenuIndexClicked OnIndexClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 MaxActionButtons = 3;

	void HandleActionClicked(int32 ButtonIndex);
	void RefreshActionButtons();

	int32 SelectedActionIndex = 0;
	bool bButtonVisible[MaxActionButtons] = { true, false, false };
	bool bButtonEnabled[MaxActionButtons] = { true, false, false };

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> XPLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsLabel;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleClickButton>> ActionButtons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBattleShapeMarkerWidget>> ActionCursors;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTextBlock>> ActionLabels;
};
