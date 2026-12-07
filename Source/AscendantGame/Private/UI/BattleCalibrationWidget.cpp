#include "UI/BattleCalibrationWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/World.h"
#include "Rendering/DrawElements.h"
#include "Game/BattlePlayerController.h"
#include "UI/BattleCommandMenuWidget.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleCalibrationWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleCalibrationWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}

	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CalibCardSize"));
	CardSize->SetWidthOverride(440.0f);
	CardSize->SetHeightOverride(360.0f);
	WidgetTree->RootWidget = CardSize;

	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CalibCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(20.0f, 18.0f));
	CardSize->SetContent(CardBorder);

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	CardBorder->SetContent(OuterBox);

	UTextBlock* TitleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleLabel"));
	TitleLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true));
	TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	TitleLabel->SetText(BattleText::Get(TEXT("Calib_Title")));
	if (UVerticalBoxSlot* TitleSlot = OuterBox->AddChildToVerticalBox(TitleLabel))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	StatusText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("StatusText"));
	StatusText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	StatusText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	StatusText->SetAutoWrapText(true);
	StatusText->SetText(BattleText::Get(TEXT("Calib_Instructions")));
	if (UVerticalBoxSlot* StatusSlot = OuterBox->AddChildToVerticalBox(StatusText))
	{
		StatusSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	// Reserve center space for NativePaint pulse rings
	USpacer* RingArea = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("RingArea"));
	RingArea->SetSize(FVector2D(1.0, 200.0));
	if (UVerticalBoxSlot* AreaSlot = OuterBox->AddChildToVerticalBox(RingArea))
	{
		AreaSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	}

	ActionRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ActionRow"));
	ActionRow->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* ActionSlot = OuterBox->AddChildToVerticalBox(ActionRow))
	{
		ActionSlot->SetHorizontalAlignment(HAlign_Center);
		ActionSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}

	ApplyButton = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TEXT("ApplyButton"));
	ApplyButton->BindClickIndex(0);
	ApplyButton->OnIndexClicked.AddUObject(this, &UBattleCalibrationWidget::HandleActionButtonClicked);
	ApplyButton->SetStyle(BattleUIStyle::RowButtonStyle(true, true));
	if (UHorizontalBoxSlot* ApplySlot = ActionRow->AddChildToHorizontalBox(ApplyButton))
	{
		ApplySlot->SetPadding(FMargin(6.0f, 0.0f));
	}
	UHorizontalBox* ApplyContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("ApplyContent"));
	ApplyButton->SetContent(ApplyContent);

	ApplyCursor = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("ApplyCursor"));
	ApplyCursor->SetMarker(EBattleMarkerShape::RightTriangle, BattleUIStyle::PerfectColor(), 14.0f);
	if (UHorizontalBoxSlot* CursorSlot = ApplyContent->AddChildToHorizontalBox(ApplyCursor))
	{
		CursorSlot->SetVerticalAlignment(VAlign_Center);
		CursorSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
	}

	ApplyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ApplyLabel"));
	ApplyLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	ApplyLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	ApplyLabel->SetText(BattleText::Get(TEXT("Calib_Apply")));
	if (UHorizontalBoxSlot* LabelSlot = ApplyContent->AddChildToHorizontalBox(ApplyLabel))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}

	RetryButton = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TEXT("RetryButton"));
	RetryButton->BindClickIndex(1);
	RetryButton->OnIndexClicked.AddUObject(this, &UBattleCalibrationWidget::HandleActionButtonClicked);
	RetryButton->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
	if (UHorizontalBoxSlot* RetrySlot = ActionRow->AddChildToHorizontalBox(RetryButton))
	{
		RetrySlot->SetPadding(FMargin(6.0f, 0.0f));
	}
	UHorizontalBox* RetryContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RetryContent"));
	RetryButton->SetContent(RetryContent);

	RetryCursor = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass(), TEXT("RetryCursor"));
	RetryCursor->SetMarker(EBattleMarkerShape::RightTriangle, BattleUIStyle::PerfectColor(), 14.0f);
	RetryCursor->SetVisibility(ESlateVisibility::Hidden);
	if (UHorizontalBoxSlot* CursorSlot = RetryContent->AddChildToHorizontalBox(RetryCursor))
	{
		CursorSlot->SetVerticalAlignment(VAlign_Center);
		CursorSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
	}

	RetryLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RetryLabel"));
	RetryLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	RetryLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	RetryLabel->SetText(BattleText::Get(TEXT("Calib_Retry")));
	if (UHorizontalBoxSlot* LabelSlot = RetryContent->AddChildToHorizontalBox(RetryLabel))
	{
		LabelSlot->SetVerticalAlignment(VAlign_Center);
	}
}

void UBattleCalibrationWidget::StartCalibration(double NowSeconds)
{
	Calibration.Reset();
	bStarted = true;
	bSelectionInitializedForCompletion = false;
	SelectedPostRunButton = 0;
	StartTimeSeconds = NowSeconds;
	LastClockSeconds = NowSeconds;
	CurrentElapsed = 0.0;
	EmittedPulseMask = 0;

	if (StatusText)
	{
		StatusText->SetText(BattleText::Get(TEXT("Calib_Instructions")));
	}
	if (ActionRow)
	{
		ActionRow->SetVisibility(ESlateVisibility::Collapsed);
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UBattleCalibrationWidget::RecordPress(double PressSeconds)
{
	if (!IsRunning())
	{
		return;
	}
	Calibration.RecordPress(PressSeconds - StartTimeSeconds);
	Invalidate(EInvalidateWidgetReason::Paint);
}

bool UBattleCalibrationWidget::IsRunning() const
{
	return bStarted && CurrentElapsed < Calibration.TotalDuration();
}

bool UBattleCalibrationWidget::IsComplete() const
{
	return bStarted && CurrentElapsed >= Calibration.TotalDuration();
}

void UBattleCalibrationWidget::SetClock(double NowSeconds)
{
	LastClockSeconds = NowSeconds;
	if (!bStarted)
	{
		return;
	}

	const bool bWasComplete = IsComplete();
	CurrentElapsed = FMath::Max(0.0, NowSeconds - StartTimeSeconds);
	for (int32 PulseIndex = 0; PulseIndex < FLatencyCalibration::NumPulses; ++PulseIndex)
	{
		const uint8 Bit = static_cast<uint8>(1u << PulseIndex);
		if ((EmittedPulseMask & Bit) == 0u && CurrentElapsed >= Calibration.PulseTime(PulseIndex))
		{
			EmittedPulseMask |= Bit;
			OnPulseCrossed.Broadcast(PulseIndex);
		}
	}
	if (!bWasComplete && IsComplete())
	{
		SelectedPostRunButton = Calibration.HasResult() ? 0 : 1;
		bSelectionInitializedForCompletion = true;
		RefreshVisuals();
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UBattleCalibrationWidget::MovePostRunSelection(int32 Delta)
{
	if (!IsComplete() || Delta == 0)
	{
		return;
	}

	if (!Calibration.HasResult())
	{
		SelectedPostRunButton = 1;
	}
	else
	{
		SelectedPostRunButton = ((SelectedPostRunButton + (Delta % NumPostRunButtons)) + NumPostRunButtons) % NumPostRunButtons;
	}
	RefreshVisuals();
}

void UBattleCalibrationWidget::RefreshVisuals()
{
	const bool bHasEnoughSamples = Calibration.HasResult();
	if (!bHasEnoughSamples)
	{
		SelectedPostRunButton = 1;
	}
	else if (!bSelectionInitializedForCompletion)
	{
		SelectedPostRunButton = 0;
		bSelectionInitializedForCompletion = true;
	}

	if (StatusText)
	{
		if (bHasEnoughSamples)
		{
			const int32 SuggestedMs = FMath::RoundToInt(Calibration.SuggestedOffsetSeconds() * 1000.0);
			StatusText->SetText(BattleText::Format(TEXT("Calib_Result"), { FText::AsNumber(SuggestedMs) }));
		}
		else
		{
			StatusText->SetText(BattleText::Get(TEXT("Calib_NeedMore")));
		}
	}

	if (ActionRow)
	{
		ActionRow->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}

	const bool bApplyEnabled = bHasEnoughSamples;
	const bool bApplySelected = bApplyEnabled && (SelectedPostRunButton == 0);
	if (ApplyButton)
	{
		ApplyButton->SetIsEnabled(bApplyEnabled);
		ApplyButton->SetStyle(BattleUIStyle::RowButtonStyle(bApplySelected, bApplyEnabled));
	}
	if (ApplyCursor)
	{
		ApplyCursor->SetVisibility(bApplySelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (ApplyLabel)
	{
		ApplyLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bApplySelected));
		ApplyLabel->SetColorAndOpacity(FSlateColor(bApplyEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
	}

	const bool bRetrySelected = (SelectedPostRunButton == 1);
	if (RetryButton)
	{
		RetryButton->SetIsEnabled(true);
		RetryButton->SetStyle(BattleUIStyle::RowButtonStyle(bRetrySelected, true));
	}
	if (RetryCursor)
	{
		RetryCursor->SetVisibility(bRetrySelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (RetryLabel)
	{
		RetryLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bRetrySelected));
		RetryLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	}
}

void UBattleCalibrationWidget::HandleActionButtonClicked(int32 ButtonIndex)
{
	if (!IsComplete())
	{
		return;
	}

	if (ButtonIndex == 0 && Calibration.HasResult())
	{
		SelectedPostRunButton = 0;
		RefreshVisuals();

		if (OnApplyClicked.IsBound())
		{
			OnApplyClicked.Execute();
			return;
		}

		ABattlePlayerController* BattlePC = GetOwningPlayer<ABattlePlayerController>();
		if (!BattlePC)
		{
			if (UUserWidget* OuterHUD = GetTypedOuter<UUserWidget>())
			{
				BattlePC = OuterHUD->GetOwningPlayer<ABattlePlayerController>();
			}
		}
		if (!BattlePC)
		{
			if (const UWorld* World = GetWorld())
			{
				BattlePC = World->GetFirstPlayerController<ABattlePlayerController>();
			}
		}
		if (BattlePC)
		{
			BattlePC->HandleConfirm();
		}
	}
	else if (ButtonIndex == 1)
	{
		SelectedPostRunButton = 1;
		StartCalibration(LastClockSeconds);
	}
}

int32 UBattleCalibrationWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bStarted)
	{
		return BaseLayer;
	}

	const FVector2f LocalSize(AllottedGeometry.GetLocalSize());
	const FVector2f Center(LocalSize.X * 0.5f, LocalSize.Y * 0.48f);
	const float TargetRadius = 30.0f;
	const float MaxRadius = 86.0f;
	const FPaintGeometry PaintGeo = AllottedGeometry.ToPaintGeometry();
	const uint32 MarkerLayer = static_cast<uint32>(BaseLayer + 1);
	const uint32 PulseLayer = static_cast<uint32>(BaseLayer + 2);

	BattleUIStyle::DrawCircle(OutDrawElements, MarkerLayer, PaintGeo, Center, TargetRadius, BattleUIStyle::PerfectColor(), 3.0f, 48);

	if (IsRunning())
	{
		for (int32 PulseIndex = 0; PulseIndex < FLatencyCalibration::NumPulses; ++PulseIndex)
		{
			const double TimeToPulse = Calibration.PulseTime(PulseIndex) - CurrentElapsed;
			if (TimeToPulse > FLatencyCalibration::PulseInterval || TimeToPulse < -0.10)
			{
				continue;
			}

			const float Alpha = FMath::Clamp(static_cast<float>(TimeToPulse / FLatencyCalibration::PulseInterval), 0.0f, 1.0f);
			const float Radius = FMath::Lerp(TargetRadius, MaxRadius, Alpha);
			BattleUIStyle::DrawCircle(OutDrawElements, PulseLayer, PaintGeo, Center, Radius, BattleUIStyle::PartyColor(), 3.2f, 48);
		}
	}

	// Sample pips
	const int32 RecordedSamples = Calibration.NumSamples();
	const float PipSpacing = 18.0f;
	const float StartX = Center.X - 0.5f * static_cast<float>(FLatencyCalibration::NumPulses - 1) * PipSpacing;
	const float PipY = Center.Y + MaxRadius + 18.0f;
	for (int32 PipIndex = 0; PipIndex < FLatencyCalibration::NumPulses; ++PipIndex)
	{
		const FVector2f PipCenter(StartX + static_cast<float>(PipIndex) * PipSpacing, PipY);
		if (PipIndex < RecordedSamples)
		{
			BattleUIStyle::DrawStar(OutDrawElements, PulseLayer, PaintGeo, PipCenter, 5.5f, BattleUIStyle::GoodColor(), 2.0f);
		}
		else
		{
			BattleUIStyle::DrawCircle(OutDrawElements, PulseLayer, PaintGeo, PipCenter, 4.5f, BattleUIStyle::MutedTextColor(), 1.6f, 14);
		}
	}

	return static_cast<int32>(PulseLayer);
}
