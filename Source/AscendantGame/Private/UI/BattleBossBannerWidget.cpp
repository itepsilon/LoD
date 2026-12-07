#include "UI/BattleBossBannerWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "UI/BattleHudViewModel.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleBossBannerWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleBossBannerWidget::NativeOnInitialized()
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

	USizeBox* RootSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BossBannerSize"));
	RootSize->SetWidthOverride(560.0f);
	WidgetTree->RootWidget = RootSize;

	CardBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BossCardBorder"));
	CardBorder->SetBrush(FSlateColorBrush(BattleUIStyle::PanelColor()));
	CardBorder->SetPadding(FMargin(16.0f, 10.0f));
	RootSize->SetContent(CardBorder);

	UVerticalBox* Stack = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("BossBannerStack"));
	CardBorder->SetContent(Stack);

	// Header row: Boss name (left, gold) + active phase & element badge (right, element tint)
	UHorizontalBox* HeaderBox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BossHeaderBox"));
	if (UVerticalBoxSlot* HeaderSlot = Stack->AddChildToVerticalBox(HeaderBox))
	{
		HeaderSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 6.0f));
	}

	BossNameText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossNameText"));
	BossNameText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true));
	BossNameText->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	if (UHorizontalBoxSlot* NameSlot = HeaderBox->AddChildToHorizontalBox(BossNameText))
	{
		NameSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		NameSlot->SetVerticalAlignment(VAlign_Center);
	}

	PhaseBadgeText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossPhaseBadgeText"));
	PhaseBadgeText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeBody, true));
	PhaseBadgeText->SetColorAndOpacity(FSlateColor(BattleUIStyle::PerfectColor()));
	if (UHorizontalBoxSlot* PhaseSlot = HeaderBox->AddChildToHorizontalBox(PhaseBadgeText))
	{
		PhaseSlot->SetVerticalAlignment(VAlign_Center);
		PhaseSlot->SetPadding(FMargin(12.0f, 0.0f, 0.0f, 0.0f));
	}

	// HP bar (height 14.0f) tinted to active element color
	USizeBox* HPBarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("BossHPBarSize"));
	HPBarSize->SetHeightOverride(14.0f);
	if (UVerticalBoxSlot* BarSlot = Stack->AddChildToVerticalBox(HPBarSize))
	{
		BarSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 4.0f));
	}

	HPBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass(), TEXT("BossHPBar"));
	HPBar->SetWidgetStyle(BattleUIStyle::FlatBarStyle(FLinearColor::White));
	HPBar->SetFillColorAndOpacity(BattleUIStyle::EnemyColor());
	HPBar->SetPercent(1.0f);
	HPBarSize->SetContent(HPBar);

	// HP text ("2400 / 2400 HP")
	HPValueText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossHPValueText"));
	HPValueText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	HPValueText->SetColorAndOpacity(FSlateColor(BattleUIStyle::TextColor()));
	HPValueText->SetJustification(ETextJustify::Right);
	if (UVerticalBoxSlot* ValueSlot = Stack->AddChildToVerticalBox(HPValueText))
	{
		ValueSlot->SetHorizontalAlignment(HAlign_Right);
		ValueSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, 2.0f));
	}

	// Sovereign Judgment telegraphed warning strip (collapsed unless bInWindupActive)
	WarningBorder = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("BossWarningBorder"));
	WarningBorder->SetBrush(FSlateColorBrush(FLinearColor(0.42f, 0.08f, 0.06f, 0.92f)));
	WarningBorder->SetPadding(FMargin(10.0f, 5.0f));
	WarningBorder->SetVisibility(ESlateVisibility::Collapsed);
	if (UVerticalBoxSlot* WarningSlot = Stack->AddChildToVerticalBox(WarningBorder))
	{
		WarningSlot->SetPadding(FMargin(0.0f, 6.0f, 0.0f, 0.0f));
	}

	WarningText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("BossWarningText"));
	WarningText->SetFont(BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true));
	WarningText->SetColorAndOpacity(FSlateColor(FLinearColor(1.0f, 0.72f, 0.24f, 1.0f)));
	WarningText->SetJustification(ETextJustify::Center);
	WarningText->SetText(BattleText::Get(TEXT("Boss_JudgmentWarning")));
	WarningBorder->SetContent(WarningText);
}

void UBattleBossBannerWidget::RefreshBossBanner(
	const FText& InBossName,
	int32 InPhaseNumber,
	EBattleElement InElement,
	int32 InHP,
	int32 InMaxHP,
	bool bInWindupActive)
{
	if (!CardBorder)
	{
		return;
	}

	const int32 ClampedMaxHP = FMath::Max(1, InMaxHP);
	const int32 ClampedHP = FMath::Clamp(InHP, 0, ClampedMaxHP);
	const int32 ClampedPhase = FMath::Max(1, InPhaseNumber);
	const FLinearColor AccentColor = (InElement != EBattleElement::None)
		? BattleUIStyle::ElementColor(InElement)
		: BattleUIStyle::EnemyColor();

	if (BossNameText)
	{
		BossNameText->SetText(InBossName);
	}

	if (PhaseBadgeText)
	{
		const FText PhaseText = BattleText::Format(
			TEXT("Boss_PhaseLabel"),
			{
				FBattleHudViewModel::RomanNumeral(ClampedPhase),
				FText::FromString(FBattleHudViewModel::ElementDisplayName(InElement).ToString().ToUpper())
			});
		PhaseBadgeText->SetText(PhaseText);
		PhaseBadgeText->SetColorAndOpacity(FSlateColor(AccentColor));
	}

	if (HPBar)
	{
		HPBar->SetPercent(FBattleHudViewModel::Fraction(ClampedHP, ClampedMaxHP));
		HPBar->SetFillColorAndOpacity(AccentColor);
	}

	if (HPValueText)
	{
		const FNumberFormattingOptions& NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
		HPValueText->SetText(FText::Format(
			FTextFormat::FromString(TEXT("{0} / {1} {2}")),
			{
				FText::AsNumber(ClampedHP, &NoGrouping),
				FText::AsNumber(ClampedMaxHP, &NoGrouping),
				BattleText::Get(TEXT("Label_HP"))
			}));
	}

	if (WarningText)
	{
		WarningText->SetText(BattleText::Get(TEXT("Boss_JudgmentWarning")));
	}

	if (WarningBorder)
	{
		WarningBorder->SetVisibility(bInWindupActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

FText UBattleBossBannerWidget::GetBossNameText() const
{
	return BossNameText ? BossNameText->GetText() : FText::GetEmpty();
}

FText UBattleBossBannerWidget::GetPhaseBadgeText() const
{
	return PhaseBadgeText ? PhaseBadgeText->GetText() : FText::GetEmpty();
}

FText UBattleBossBannerWidget::GetHPText() const
{
	return HPValueText ? HPValueText->GetText() : FText::GetEmpty();
}

bool UBattleBossBannerWidget::IsWarningVisible() const
{
	return WarningBorder != nullptr && WarningBorder->GetVisibility() != ESlateVisibility::Collapsed;
}

FText UBattleBossBannerWidget::GetWarningText() const
{
	return WarningText ? WarningText->GetText() : FText::GetEmpty();
}
