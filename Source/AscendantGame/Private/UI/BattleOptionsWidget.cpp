#include "UI/BattleOptionsWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleOptionsWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleOptionsWidget::NativeOnInitialized()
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

	USizeBox* CardSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("OptionsCardSize"));
	CardSize->SetWidthOverride(440.0f);
	WidgetTree->RootWidget = CardSize;

	UBorder* CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("OptionsCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(20.0f, 18.0f));
	CardSize->SetContent(CardBorder);

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	CardBorder->SetContent(OuterBox);

	UTextBlock* TitleLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("TitleLabel"));
	TitleLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true));
	TitleLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	TitleLabel->SetText(BattleText::Get(TEXT("Options_Title")));
	if (UVerticalBoxSlot* TitleSlot = OuterBox->AddChildToVerticalBox(TitleLabel))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 12.0f));
	}

	OptionRows.SetNum(NumOptionRows);
	for (int32 RowIndex = 0; RowIndex < NumOptionRows; ++RowIndex)
	{
		UBattleClickButton* RowBtn = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass());
		RowBtn->BindClickIndex(RowIndex);
		RowBtn->OnIndexClicked.AddUObject(this, &UBattleOptionsWidget::HandleRowClicked);
		RowBtn->SetStyle(BattleUIStyle::RowButtonStyle(false, true));
		if (UVerticalBoxSlot* RowSlot = OuterBox->AddChildToVerticalBox(RowBtn))
		{
			RowSlot->SetPadding(FMargin(0.0f, 3.0f));
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		UHorizontalBox* RowBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBtn->SetContent(RowBox);

		UBattleShapeMarkerWidget* Marker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Marker->SetMarker(EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 14.0f);
		if (UHorizontalBoxSlot* MarkerSlot = RowBox->AddChildToHorizontalBox(Marker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		UTextBlock* RowLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		RowLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
		RowLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = RowBox->AddChildToHorizontalBox(RowLabel))
		{
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			LabelSlot->SetVerticalAlignment(VAlign_Center);
		}

		UTextBlock* RowValue = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		RowValue->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
		RowValue->SetColorAndOpacity(FSlateColor(BattleUIStyle::PartyColor()));
		if (UHorizontalBoxSlot* ValSlot = RowBox->AddChildToHorizontalBox(RowValue))
		{
			ValSlot->SetVerticalAlignment(VAlign_Center);
		}

		OptionRows[RowIndex].Button = RowBtn;
		OptionRows[RowIndex].CursorMarker = Marker;
		OptionRows[RowIndex].LabelText = RowLabel;
		OptionRows[RowIndex].ValueText = RowValue;
	}

	UTextBlock* HintText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintText"));
	HintText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	HintText->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	HintText->SetText(BattleText::Get(TEXT("Hint_Back")));
	if (UVerticalBoxSlot* HintSlot = OuterBox->AddChildToVerticalBox(HintText))
	{
		HintSlot->SetPadding(FMargin(0.0f, 12.0f, 0.0f, 0.0f));
	}
}

void UBattleOptionsWidget::HandleRowClicked(int32 RowIndex)
{
	OnIndexClicked.Broadcast(RowIndex);
}

namespace
{
	const TCHAR* FormatCinematicModeKey(EAscendCinematicMode Mode)
	{
		switch (Mode)
		{
		case EAscendCinematicMode::Short:
			return TEXT("Options_CineShort");
		case EAscendCinematicMode::Off:
			return TEXT("Options_CineOff");
		case EAscendCinematicMode::Full:
		default:
			return TEXT("Options_CineFull");
		}
	}
}

void UBattleOptionsWidget::ShowModel(const FBattleOptionsModel& Model, bool bInFieldEncounter)
{
	const TCHAR* RowKeys[NumOptionRows] = {
		TEXT("Options_TimingAssist"),
		TEXT("Options_AutoStrike"),
		TEXT("Options_AudioBeatGuide"),
		TEXT("Options_AscendCinematics"),
		TEXT("Options_MusicVolume"),
		TEXT("Options_SfxVolume"),
		TEXT("Options_Latency"),
		TEXT("Options_Calibrate"),
		bInFieldEncounter ? TEXT("Options_RetreatField") : TEXT("Options_RetreatToCamp"),
		TEXT("Options_Close")
	};

	const FText Values[NumOptionRows] = {
		BattleText::Get(Model.IsTimingAssistEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
		BattleText::Get(Model.IsAutoStrikeEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
		BattleText::Get(Model.IsAudioBeatGuideEnabled() ? TEXT("Options_On") : TEXT("Options_Off")),
		BattleText::Get(FormatCinematicModeKey(Model.GetAscendCinematicMode())),
		BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(Model.GetMusicVolumePercent()) }),
		BattleText::Format(TEXT("Options_PercentValue"), { FText::AsNumber(Model.GetSfxVolumePercent()) }),
		BattleText::Format(TEXT("Options_LatencyValue"), { FText::AsNumber(FMath::RoundToInt(Model.GetLatencyOffsetMs())) }),
		FText::GetEmpty(),
		FText::GetEmpty(),
		FText::GetEmpty()
	};

	const int32 Selected = Model.GetSelectedIndex();
	for (int32 RowIndex = 0; RowIndex < OptionRows.Num(); ++RowIndex)
	{
		FBattleOptionRowWidgets& Row = OptionRows[RowIndex];
		const bool bRowEnabled = Model.IsRowEnabled(RowIndex);
		const bool bIsSelected = bRowEnabled && (RowIndex == Selected);
		if (Row.Button)
		{
			Row.Button->SetVisibility(bRowEnabled ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
			Row.Button->SetIsEnabled(bRowEnabled);
			Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, bRowEnabled));
		}
		if (Row.CursorMarker)
		{
			Row.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
		}
		if (Row.LabelText)
		{
			Row.LabelText->SetText(BattleText::Get(RowKeys[RowIndex]));
			Row.LabelText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			Row.LabelText->SetColorAndOpacity(FSlateColor(bRowEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		if (Row.ValueText)
		{
			Row.ValueText->SetText(Values[RowIndex]);
		}
	}
}
