#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Input/LatencyCalibration.h"
#include "BattleCalibrationWidget.generated.h"

class UBattleClickButton;
class UBattleShapeMarkerWidget;
class UHorizontalBox;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnCalibrationPulseCrossed, int32 /*PulseIndex*/);

/**
 * Interactive 8-pulse audio/visual latency calibration dialog.
 * Draws each pulse ring shrinking onto the center target marker and computes SuggestedOffsetSeconds().
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleCalibrationWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void StartCalibration(double NowSeconds);
	void RecordPress(double PressSeconds);
	bool IsRunning() const;
	bool IsComplete() const;
	const FLatencyCalibration& GetCalibration() const { return Calibration; }
	void SetClock(double NowSeconds);
	void MovePostRunSelection(int32 Delta);
	int32 GetSelectedPostRunButton() const { return SelectedPostRunButton; }

	FOnCalibrationPulseCrossed OnPulseCrossed;
	FSimpleDelegate OnApplyClicked;

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	static constexpr int32 NumPostRunButtons = 2;

	void RefreshVisuals();
	void HandleActionButtonClicked(int32 ButtonIndex);

	FLatencyCalibration Calibration;
	bool bStarted = false;
	bool bSelectionInitializedForCompletion = false;
	double StartTimeSeconds = 0.0;
	double LastClockSeconds = 0.0;
	double CurrentElapsed = 0.0;
	int32 SelectedPostRunButton = 0;
	uint8 EmittedPulseMask = 0;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> StatusText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ActionRow;

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> ApplyButton;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> ApplyCursor;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ApplyLabel;

	UPROPERTY(Transient)
	TObjectPtr<UBattleClickButton> RetryButton;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> RetryCursor;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> RetryLabel;
};
