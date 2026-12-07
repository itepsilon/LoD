#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattleCampModel.h"
#include "UI/BattleCommandMenuWidget.h"
#include "BattleCampWidget.generated.h"

class UAscendantCampaignSubsystem;
class UTextBlock;
class UVerticalBox;
class UWrapBox;

USTRUCT()
struct FBattleCampTabWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> Button;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> Marker;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;
};

USTRUCT()
struct FBattleCampRowWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> Button;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> CursorMarker;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Label;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailBadge;
};

/**
 * Modal 5-tab Camp dialog built purely in C++ UMG.
 * Supports gamepad/keyboard navigation and mouse/touch clicks without taking Slate focus.
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleCampWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowCamp(const FBattleCampModel& Model, const UAscendantCampaignSubsystem& Subsystem);

	FText GetTitleText() const;
	FText GetDetailText() const;
	FText GetRowBadgeText(int32 RowIndex) const;
	FText GetSubActionLabelText(int32 SubIndex) const;
	FText GetSubActionBadgeText(int32 SubIndex) const;

	FOnBattleMenuIndexClicked OnTabClicked;
	FOnBattleMenuIndexClicked OnRowClicked;
	FOnBattleMenuIndexClicked OnSubActionClicked;
	FSimpleMulticastDelegate OnCloseClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 InitialPooledRows = 8;
	static constexpr int32 InitialPooledSubActions = 4;

	void EnsureRowPoolSize(int32 NeededCount);
	void EnsureSubActionPoolSize(int32 NeededCount);

	void HandleTabButtonClicked(int32 TabIndex);
	void HandleRowButtonClicked(int32 RowIndex);
	void HandleSubButtonClicked(int32 SubIndex);
	void HandleCloseButtonClicked(int32 ButtonIndex);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PouchCapacityLabel;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusBannerText;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RowsBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailText;

	UPROPERTY(Transient)
	TObjectPtr<UWrapBox> SubActionsBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> FooterHintText;

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> CloseButton;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> CloseLabel;

	UPROPERTY(Transient)
	TArray<FBattleCampTabWidgets> TabWidgets;

	UPROPERTY(Transient)
	TArray<FBattleCampRowWidgets> RowWidgets;

	UPROPERTY(Transient)
	TArray<FBattleCampRowWidgets> SubActionWidgets;
};
