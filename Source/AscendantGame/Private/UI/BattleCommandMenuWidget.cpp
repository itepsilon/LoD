#include "UI/BattleCommandMenuWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleShapeMarkerWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
	{
		SetIsFocusable(false);
		SetVisibility(ESlateVisibility::HitTestInvisible);
		SetMinimumDesiredSize(FVector2D(MarkerSize, MarkerSize));
	}
	return bSuperOk;
}

void UBattleShapeMarkerWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetMinimumDesiredSize(FVector2D(MarkerSize, MarkerSize));
}

void UBattleShapeMarkerWidget::SetMarker(EBattleMarkerShape InShape, const FLinearColor& InColor, float InDesiredSize)
{
	Shape = InShape;
	MarkerColor = InColor;
	MarkerSize = InDesiredSize;
	SetMinimumDesiredSize(FVector2D(MarkerSize, MarkerSize));
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UBattleShapeMarkerWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (Shape == EBattleMarkerShape::None)
	{
		return BaseLayer;
	}

	const FVector2f LocalSize(AllottedGeometry.GetLocalSize());
	const FVector2f Center = LocalSize * 0.5f;
	const float HalfExtent = FMath::Max(2.0f, FMath::Min(LocalSize.X, LocalSize.Y) * 0.36f);
	const FPaintGeometry PaintGeo = AllottedGeometry.ToPaintGeometry();
	const uint32 DrawLayer = static_cast<uint32>(BaseLayer + 1);

	switch (Shape)
	{
	case EBattleMarkerShape::Square:
		BattleUIStyle::DrawSquare(OutDrawElements, DrawLayer, PaintGeo, Center, HalfExtent, MarkerColor, 2.0f);
		break;
	case EBattleMarkerShape::Diamond:
		BattleUIStyle::DrawDiamond(OutDrawElements, DrawLayer, PaintGeo, Center, HalfExtent, MarkerColor, 2.0f);
		break;
	case EBattleMarkerShape::RightTriangle:
		BattleUIStyle::DrawRightTriangle(OutDrawElements, DrawLayer, PaintGeo, Center, HalfExtent, MarkerColor, 2.2f);
		break;
	case EBattleMarkerShape::None:
		break;
	}

	return static_cast<int32>(DrawLayer);
}

UBattleClickButton::UBattleClickButton()
{
	InitIsFocusable(false);
}

void UBattleClickButton::BindClickIndex(int32 InIndex)
{
	ClickIndex = InIndex;
	OnClicked.AddUniqueDynamic(this, &UBattleClickButton::HandleButtonClicked);
}

void UBattleClickButton::HandleButtonClicked()
{
	OnIndexClicked.Broadcast(ClickIndex);
}

bool UBattleCommandMenuWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleCommandMenuWidget::NativeOnInitialized()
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

	RootBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("CommandMenuBorder"));
	RootBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	RootBorder->SetPadding(FMargin(14.0f, 12.0f));
	WidgetTree->RootWidget = RootBorder;

	UVerticalBox* OuterBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("OuterBox"));
	RootBorder->SetContent(OuterBox);

	PromptTitle = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("PromptTitle"));
	PromptTitle->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	PromptTitle->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	PromptTitle->SetText(BattleText::Get(TEXT("Prompt_ChooseCommand")));
	if (UVerticalBoxSlot* TitleSlot = OuterBox->AddChildToVerticalBox(PromptTitle))
	{
		TitleSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 8.0f));
	}

	RowsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("RowsBox"));
	OuterBox->AddChildToVerticalBox(RowsBox);

	Rows.SetNum(MaxMenuRows);
	for (int32 RowIndex = 0; RowIndex < MaxMenuRows; ++RowIndex)
	{
		UBattleClickButton* RowBtn = WidgetTree->ConstructWidget<UBattleClickButton>(UBattleClickButton::StaticClass());
		RowBtn->BindClickIndex(RowIndex);
		RowBtn->OnIndexClicked.AddUObject(this, &UBattleCommandMenuWidget::HandleRowClicked);
		RowBtn->SetStyle(BattleUIStyle::RowButtonStyle(false, true));

		if (UVerticalBoxSlot* RowVSlot = RowsBox->AddChildToVerticalBox(RowBtn))
		{
			RowVSlot->SetPadding(FMargin(0.0f, 2.0f));
			RowVSlot->SetHorizontalAlignment(HAlign_Fill);
		}

		UHorizontalBox* RowContent = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		RowBtn->SetContent(RowContent);

		UBattleShapeMarkerWidget* Marker = WidgetTree->ConstructWidget<UBattleShapeMarkerWidget>(UBattleShapeMarkerWidget::StaticClass());
		Marker->SetMarker(EBattleMarkerShape::None, BattleUIStyle::PerfectColor(), 14.0f);
		if (UHorizontalBoxSlot* MarkerSlot = RowContent->AddChildToHorizontalBox(Marker))
		{
			MarkerSlot->SetVerticalAlignment(VAlign_Center);
			MarkerSlot->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		}

		UTextBlock* RowLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		RowLabel->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, false));
		RowLabel->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		if (UHorizontalBoxSlot* LabelSlot = RowContent->AddChildToHorizontalBox(RowLabel))
		{
			LabelSlot->SetVerticalAlignment(VAlign_Center);
			LabelSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		}

		Rows[RowIndex].Button = RowBtn;
		Rows[RowIndex].CursorMarker = Marker;
		Rows[RowIndex].Label = RowLabel;
		RowBtn->SetVisibility(ESlateVisibility::Collapsed);
	}

	HintFooter = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("HintFooter"));
	HintFooter->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, false));
	HintFooter->SetColorAndOpacity(FSlateColor(BattleUIStyle::MutedTextColor()));
	HintFooter->SetText(BattleText::Get(TEXT("Hint_Confirm")));
	if (UVerticalBoxSlot* FooterSlot = OuterBox->AddChildToVerticalBox(HintFooter))
	{
		FooterSlot->SetPadding(FMargin(0.0f, 8.0f, 0.0f, 0.0f));
	}

	SetVisibility(ESlateVisibility::Collapsed);
}

void UBattleCommandMenuWidget::HandleRowClicked(int32 RowIndex)
{
	OnIndexClicked.Broadcast(RowIndex);
}

void UBattleCommandMenuWidget::ShowModel(
	const FBattleCommandMenuModel& Model,
	TFunctionRef<FText(int32)> NameOf,
	TFunction<FText(FName)> ItemNameOf,
	TFunction<FText(FName)> SpellNameOf)
{
	const EBattleMenuStep Step = Model.GetStep();
	if (Step == EBattleMenuStep::Hidden)
	{
		SetVisibility(ESlateVisibility::Collapsed);
		return;
	}

	if (!PromptTitle || !HintFooter)
	{
		return;
	}

	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	auto PopulateTargetRows = [&](const TCHAR* PromptKey, const FLinearColor& UnselectedMarkerColor)
	{
		PromptTitle->SetText(BattleText::Get(PromptKey));
		HintFooter->SetText(BattleText::Get(TEXT("Hint_Back")));

		const TArray<int32>& Targets = Model.GetTargets();
		const int32 SelectedSlot = Model.GetSelectedTargetSlot();

		for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
		{
			FMenuRowWidgets& Row = Rows[RowIndex];
			if (RowIndex >= Targets.Num())
			{
				Row.Button->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const bool bIsSelected = (RowIndex == SelectedSlot);
			Row.Button->SetVisibility(ESlateVisibility::Visible);
			Row.Button->SetIsEnabled(true);
			Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, true));
			Row.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::Diamond,
				bIsSelected ? BattleUIStyle::PerfectColor() : UnselectedMarkerColor,
				14.0f);
			Row.Label->SetText(NameOf(Targets[RowIndex]));
			Row.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			Row.Label->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
		}
	};

	switch (Step)
	{
	case EBattleMenuStep::ChooseCommand:
	{
		PromptTitle->SetText(BattleText::Get(TEXT("Prompt_ChooseCommand")));
		HintFooter->SetText(BattleText::Get(TEXT("Hint_Confirm")));

		const TArray<FBattleCommandOption>& Options = Model.GetOptions();
		const int32 Selected = Model.GetSelectedOption();
		const bool bAscended = Model.IsActiveHeroAscended();

		for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
		{
			FMenuRowWidgets& Row = Rows[RowIndex];
			if (RowIndex >= Options.Num())
			{
				Row.Button->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const FBattleCommandOption& Option = Options[RowIndex];
			const bool bIsSelected = (RowIndex == Selected);

			Row.Button->SetVisibility(ESlateVisibility::Visible);
			Row.Button->SetIsEnabled(Option.bEnabled);
			Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, Option.bEnabled));
			Row.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
			Row.Label->SetText(FBattleHudViewModel::CommandLabel(Option.Command, bAscended));
			Row.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			Row.Label->SetColorAndOpacity(FSlateColor(Option.bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		break;
	}

	case EBattleMenuStep::ChooseTarget:
		PopulateTargetRows(TEXT("Prompt_ChooseTarget"), BattleUIStyle::EnemyColor());
		break;

	case EBattleMenuStep::ChooseItem:
	{
		PromptTitle->SetText(BattleText::Get(TEXT("Prompt_ChooseItem")));
		HintFooter->SetText(BattleText::Get(TEXT("Hint_Back")));

		const TArray<FBattleCommandMenuItemRow>& ItemRows = Model.GetItemRows();
		const int32 SelectedRow = Model.GetSelectedItemRow();

		for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
		{
			FMenuRowWidgets& Row = Rows[RowIndex];
			if (RowIndex >= ItemRows.Num())
			{
				Row.Button->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const FBattleCommandMenuItemRow& ItemRow = ItemRows[RowIndex];
			const bool bIsSelected = (RowIndex == SelectedRow);
			const FText ItemDisplayName = ItemNameOf ? ItemNameOf(ItemRow.ItemId) : FText::FromName(ItemRow.ItemId);
			const FText RowLabelText = FText::Format(
				FTextFormat::FromString(TEXT("{0} x{1}")),
				{ ItemDisplayName, FText::AsNumber(ItemRow.Quantity) });

			Row.Button->SetVisibility(ESlateVisibility::Visible);
			Row.Button->SetIsEnabled(ItemRow.bEnabled);
			Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, ItemRow.bEnabled));
			Row.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
			Row.Label->SetText(RowLabelText);
			Row.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			Row.Label->SetColorAndOpacity(FSlateColor(ItemRow.bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		break;
	}

	case EBattleMenuStep::ChooseAllyTarget:
		PopulateTargetRows(TEXT("Prompt_ChooseAlly"), BattleUIStyle::HealColor());
		break;

	case EBattleMenuStep::ChooseSpell:
	{
		PromptTitle->SetText(BattleText::Get(TEXT("Prompt_ChooseSpell")));
		HintFooter->SetText(BattleText::Get(TEXT("Hint_Back")));

		const TArray<FBattleCommandMenuSpellRow>& SpellRows = Model.GetSpellRows();
		const int32 SelectedRow = Model.GetSelectedSpellRow();
		const FText MPLabel = BattleText::Get(TEXT("Label_MP"));

		for (int32 RowIndex = 0; RowIndex < Rows.Num(); ++RowIndex)
		{
			FMenuRowWidgets& Row = Rows[RowIndex];
			if (RowIndex >= SpellRows.Num())
			{
				Row.Button->SetVisibility(ESlateVisibility::Collapsed);
				continue;
			}

			const FBattleCommandMenuSpellRow& SpellRow = SpellRows[RowIndex];
			const bool bIsSelected = (RowIndex == SelectedRow);
			const FText SpellDisplayName = SpellNameOf ? SpellNameOf(SpellRow.SpellId) : FText::FromName(SpellRow.SpellId);
			const FText RowLabelText = FText::Format(
				FTextFormat::FromString(TEXT("{0} ({1} {2})")),
				{ SpellDisplayName, FText::AsNumber(SpellRow.MPCost), MPLabel });

			Row.Button->SetVisibility(ESlateVisibility::Visible);
			Row.Button->SetIsEnabled(SpellRow.bEnabled);
			Row.Button->SetStyle(BattleUIStyle::RowButtonStyle(bIsSelected, SpellRow.bEnabled));
			Row.CursorMarker->SetMarker(
				bIsSelected ? EBattleMarkerShape::RightTriangle : EBattleMarkerShape::None,
				BattleUIStyle::PerfectColor(),
				14.0f);
			Row.Label->SetText(RowLabelText);
			Row.Label->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, bIsSelected));
			Row.Label->SetColorAndOpacity(FSlateColor(SpellRow.bEnabled ? BattleUIStyle::TextColor() : BattleUIStyle::DisabledColor()));
		}
		break;
	}

	case EBattleMenuStep::Hidden:
	default:
		break;
	}
}
