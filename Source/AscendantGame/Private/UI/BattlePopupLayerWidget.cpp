#include "UI/BattlePopupLayerWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Spacer.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "UI/BattleUIStyle.h"

namespace
{
	FLinearColor ColorForPopupStyle(EBattlePopupStyle Style)
	{
		switch (Style)
		{
		case EBattlePopupStyle::Damage:
			return BattleUIStyle::TextColor();
		case EBattlePopupStyle::Heal:
			return BattleUIStyle::HealColor();
		case EBattlePopupStyle::Perfect:
		case EBattlePopupStyle::DialHit:
		case EBattlePopupStyle::Mastery:
			return BattleUIStyle::PerfectColor();
		case EBattlePopupStyle::Good:
			return BattleUIStyle::GoodColor();
		case EBattlePopupStyle::Miss:
			return BattleUIStyle::MissColor();
		case EBattlePopupStyle::Counter:
		case EBattlePopupStyle::PowerUp:
			return BattleUIStyle::CounterColor();
		case EBattlePopupStyle::Weak:
			return BattleUIStyle::WeakColor();
		case EBattlePopupStyle::Resist:
			return BattleUIStyle::ResistColor();
		case EBattlePopupStyle::Status:
			return BattleUIStyle::StatusColor();
		}
		return BattleUIStyle::TextColor();
	}

	void DrawPopupIcon(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& IconCenter,
		EBattlePopupStyle Style,
		const FLinearColor& Color)
	{
		switch (Style)
		{
		case EBattlePopupStyle::Perfect:
		case EBattlePopupStyle::Mastery:
		case EBattlePopupStyle::Weak:
			BattleUIStyle::DrawStar(OutDrawElements, LayerId, PaintGeo, IconCenter, 7.5f, Color, 2.2f);
			break;
		case EBattlePopupStyle::Good:
		case EBattlePopupStyle::DialHit:
			BattleUIStyle::DrawCircle(OutDrawElements, LayerId, PaintGeo, IconCenter, 6.5f, Color, 2.2f, 20);
			break;
		case EBattlePopupStyle::Miss:
			BattleUIStyle::DrawCross(OutDrawElements, LayerId, PaintGeo, IconCenter, 6.0f, Color, 2.5f);
			break;
		case EBattlePopupStyle::Counter:
		case EBattlePopupStyle::PowerUp:
		case EBattlePopupStyle::Status:
			BattleUIStyle::DrawDiamond(OutDrawElements, LayerId, PaintGeo, IconCenter, 7.0f, Color, 2.4f);
			break;
		case EBattlePopupStyle::Heal:
			BattleUIStyle::DrawPlus(OutDrawElements, LayerId, PaintGeo, IconCenter, 6.5f, Color, 2.5f);
			break;
		case EBattlePopupStyle::Damage:
		case EBattlePopupStyle::Resist:
			BattleUIStyle::DrawSquare(OutDrawElements, LayerId, PaintGeo, IconCenter, 5.5f, Color, 2.0f);
			break;
		}
	}
}

bool UBattlePopupLayerWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattlePopupLayerWidget::NativeOnInitialized()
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

	SetVisibility(ESlateVisibility::HitTestInvisible);
	USpacer* RootSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("PopupSpacer"));
	WidgetTree->RootWidget = RootSpacer;
}

void UBattlePopupLayerWidget::AddPopup(const FText& Text, const FVector& WorldLocation, EBattlePopupStyle Style)
{
	Queue.Add(Text, WorldLocation, Style);
	Invalidate(EInvalidateWidgetReason::Paint);
}

void UBattlePopupLayerWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const bool bHadPopups = !Queue.GetPopups().IsEmpty();
	Queue.Tick(InDeltaTime);
	if (bHadPopups)
	{
		Invalidate(EInvalidateWidgetReason::Paint);
	}
}

int32 UBattlePopupLayerWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const TArray<FBattlePopup>& ActivePopups = Queue.GetPopups();
	if (ActivePopups.IsEmpty())
	{
		return BaseLayer;
	}

	const APlayerController* OwningPC = GetOwningPlayer();
	if (!OwningPC)
	{
		return BaseLayer;
	}

	const float ViewportScale = FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), KINDA_SMALL_NUMBER);
	const FPaintGeometry FullGeo = AllottedGeometry.ToPaintGeometry();
	const uint32 IconLayer = static_cast<uint32>(BaseLayer + 1);
	const uint32 TextLayer = static_cast<uint32>(BaseLayer + 2);
	const FSlateFontInfo PopupFont = BattleUIStyle::Font(BattleUIStyle::FontSizePopup, true);

	for (const FBattlePopup& Popup : ActivePopups)
	{
		FVector2D ScreenPixels = FVector2D::ZeroVector;
		if (!OwningPC->ProjectWorldLocationToScreen(Popup.WorldLocation, ScreenPixels, true))
		{
			continue;
		}

		const float Alpha = FBattlePopupQueue::Opacity(Popup);
		if (Alpha <= KINDA_SMALL_NUMBER)
		{
			continue;
		}

		FLinearColor Color = ColorForPopupStyle(Popup.Style);
		Color.A *= Alpha;

		const FVector2f AnchorPos(
			static_cast<float>(ScreenPixels.X) / ViewportScale,
			(static_cast<float>(ScreenPixels.Y) / ViewportScale) - FBattlePopupQueue::RiseOffset(Popup));

		const FVector2f IconCenter(AnchorPos.X - 14.0f, AnchorPos.Y);
		DrawPopupIcon(OutDrawElements, IconLayer, FullGeo, IconCenter, Popup.Style, Color);

		const FPaintGeometry TextGeo = AllottedGeometry.ToPaintGeometry(
			FVector2f(220.0f, 28.0f),
			FSlateLayoutTransform(FVector2f(AnchorPos.X, AnchorPos.Y - 11.0f)));
		FSlateDrawElement::MakeText(
			OutDrawElements,
			TextLayer,
			TextGeo,
			Popup.Text,
			PopupFont,
			ESlateDrawEffect::None,
			Color);
	}

	return static_cast<int32>(TextLayer);
}
