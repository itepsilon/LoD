#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Field/FieldThreatModel.h"
#include "FieldHUDWidget.generated.h"

class FBattleCampModel;
class FBattleOptionsModel;
class UAscendantCampaignSubsystem;
class UBattleCalibrationWidget;
class UBattleCampWidget;
class UBattleOptionsWidget;
class UBattleShapeMarkerWidget;
class UBorder;
class UCanvasPanel;
class UHorizontalBox;
class UOverlay;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UVerticalBox;
class UWidget;

USTRUCT()
struct FFieldPartyStripRowWidgets
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RowBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RowStack;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HeaderBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> NameLevelText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> SPText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> MPText;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> HPBox;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> HPBarSize;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HPBar;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HPValueText;
};

/**
 * Root C++-constructed UMG HUD for 3D Sanctum Approach exploration.
 * Hosts Zone Banner + Controls Hint, Threat Sigil Badge, 3-Hero Party Strip,
 * Contextual Interact Prompt, Toast Banner, shared Camp/Options/Calibration Modals, and Transition Overlay.
 */
UCLASS()
class ASCENDANTGAME_API UFieldHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	void RefreshZone(const FText& InZoneName);
	void RefreshThreat(EFieldThreatTier InTier, float InNormalizedThreat, bool bInCampaignCleared = false);
	void RefreshPartyStrip(const UAscendantCampaignSubsystem& InSubsystem);
	void SetInteractPrompt(const FText& InPrompt, bool bInVisible);
	void ShowToast(const FText& InMessage, float InDurationSeconds = 2.6f);
	void AdvanceToast(float InDeltaSeconds);
	void SetTransitionOverlay(const FLinearColor& InColor, float InAlpha);

	void ShowCamp(const FBattleCampModel& InModel, const UAscendantCampaignSubsystem& InSubsystem);
	void ShowOptions(const FBattleOptionsModel& InModel);
	void ShowCalibration(double InNowSeconds);
	void CloseModal();

	UBattleCampWidget* GetCampWidget() const { return CampWidget.Get(); }
	UBattleOptionsWidget* GetOptionsWidget() const { return OptionsWidget.Get(); }
	UBattleCalibrationWidget* GetCalibrationWidget() const { return CalibrationWidget.Get(); }

	FText GetZoneText() const;
	FText GetThreatTierText() const;
	float GetThreatPercent() const { return CurrentThreatPercent; }
	FText GetInteractPromptText() const;
	bool IsInteractPromptVisible() const;
	FText GetToastText() const;
	bool IsToastVisible() const;
	float GetTransitionOverlayAlpha() const { return TransitionOverlayAlpha; }
	int32 GetPartyRowCount() const { return VisiblePartyRowCount; }
	FText GetPartyMPText(int32 RowIndex) const;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 InitialPartyRows = 3;

	void EnsurePartyRowPoolSize(int32 InNeededCount);
	void CollapseModalWidgets();

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> RootCanvas;

	// Top-left zone banner + controls hint
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ZonePanelBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ZonePanelBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ZoneBannerText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ControlsHintText;

	// Top-center Threat Sigil badge
	UPROPERTY(Transient)
	TObjectPtr<UBorder> ThreatPanelBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> ThreatPanelBox;

	UPROPERTY(Transient)
	TObjectPtr<UHorizontalBox> ThreatHeaderBox;

	UPROPERTY(Transient)
	TObjectPtr<UBattleShapeMarkerWidget> ThreatMarkerWidget;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ThreatTierText;

	UPROPERTY(Transient)
	TObjectPtr<USizeBox> ThreatBarSize;

	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> ThreatProgressBar;

	// Top-right party status strip
	UPROPERTY(Transient)
	TObjectPtr<UBorder> PartyStripBorder;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> PartyStripBox;

	UPROPERTY(Transient)
	TArray<FFieldPartyStripRowWidgets> PartyRows;

	// Bottom-center prompt + toast
	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> BottomPromptBox;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ToastBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> ToastText;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> InteractPromptBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> InteractPromptText;

	// Modal layer (Camp / Options / Calibration)
	UPROPERTY(Transient)
	TObjectPtr<UOverlay> ModalLayer;

	UPROPERTY(Transient)
	TObjectPtr<UBorder> ModalBackdrop;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCampWidget> CampWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleOptionsWidget> OptionsWidget;

	UPROPERTY(Transient)
	TObjectPtr<UBattleCalibrationWidget> CalibrationWidget;

	// Full-screen transition overlay
	UPROPERTY(Transient)
	TObjectPtr<UBorder> TransitionOverlay;

	float CurrentThreatPercent = 0.0f;
	float ToastRemainingSeconds = 0.0f;
	float TransitionOverlayAlpha = 0.0f;
	int32 VisiblePartyRowCount = 0;
};
