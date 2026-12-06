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
	UTextBlock* ApplyLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("ApplyLabel"));
	ApplyLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	ApplyLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	ApplyLabel->SetText(BattleText::Get(TEXT("Calib_Apply")));
	ApplyButton->SetContent(ApplyLabel);

	RetryButton = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass(), TEXT("RetryButton"));
	RetryButton->BindClickIndex(1);
	RetryButton->OnIndexClicked.AddUObject(this, &UBattleCalibrationWidget::HandleActionButtonClicked);
	RetryButton->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
	if (UHorizontalBoxSlot* RetrySlot = ActionRow->AddChildToHorizontalBox(RetryButton))
	{
		RetrySlot->SetPadding(FMargin(6.0f, 0.0f));
	}
	UTextBlock* RetryLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RetryLabel"));
	RetryLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
	RetryLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	RetryLabel->SetText(BattleText::Get(TEXT("Calib_Retry")));
	RetryButton->SetContent(RetryLabel);
}

void UBattleCalibrationWidget::StartCalibration(double NowSeconds)
{
	Calibration.Reset();
	bStarted = true;
	StartTimeSeconds = NowSeconds;
	LastClockSeconds = NowSeconds;
	CurrentElapsed = 0.0;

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
	if (!bWasComplete && IsComplete())
	{
		RefreshResultControls();
	}
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UBattleCalibrationWidget::RefreshResultControls()
{
	const bool bHasEnoughSamples = Calibration.HasResult();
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
	if (ApplyButton)
	{
		ApplyButton->SetIsEnabled(bHasEnoughSamples);
		ApplyButton->SetStyle(BattleUIStyle::RowButtonStyle(bHasEnoughSamples, bHasEnoughSamples));
	}
	if (RetryButton)
	{
		RetryButton->SetStyle(BattleUIStyle::RowButtonStyle(!bHasEnoughSamples, true));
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
		ABattlePlayerController* BattlePC = GetOwningPlayer<ABattlePlayerController>();
		if (!BattlePC)
		{
			if (UUserWidget* OuterHUD = GetTypedOuter<UUserWidget>())
			{
				BattlePC = OuterHUD->GetOwningPlayer<ABattlePlayerController>();
			}
		}
		if (BattlePC)
		{
			BattlePC->HandleConfirm();
		}
	}
	else if (ButtonIndex == 1)
	{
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
	const FVector2f Center(LocalSize.X * 0.5f, LocalSize.Y * 0.54f);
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
