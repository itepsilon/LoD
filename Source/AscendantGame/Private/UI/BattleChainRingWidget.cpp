#include "UI/BattleChainRingWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Spacer.h"
#include "Rendering/DrawElements.h"
#include "BattleChainStrike.h"
#include "UI/BattlePromptMath.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleChainRingWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleChainRingWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);
	SetMinimumDesiredSize(FVector2D(280.0, 280.0));

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
	USpacer* RootSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("RingSpacer"));
	RootSpacer->SetSize(FVector2D(280.0, 280.0));
	WidgetTree->RootWidget = RootSpacer;
}

void UBattleChainRingWidget::SetState(const FChainStrikeRun* Run, double DisplayTime)
{
	if (!Run || Run->IsFinished())
	{
		bHasActiveRun = false;
		CachedBeats.Reset();
		Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	bHasActiveRun = true;
	CachedBeats.Reset();
	CachedBeats.Append(Run->GetDefinition().Beats);
	CachedTiming = Run->GetTiming();
	CachedCurrentBeat = Run->GetCurrentBeat();
	CachedCounterBeat = Run->GetCounterBeatIndex();
	CachedDisplayTime = DisplayTime;
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UBattleChainRingWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bHasActiveRun || CachedCurrentBeat >= CachedBeats.Num())
	{
		return BaseLayer;
	}

	const FVector2f LocalSize(AllottedGeometry.GetLocalSize());
	const FVector2f Center(LocalSize.X * 0.5f, LocalSize.Y * 0.54f);
	const float TargetRadius = 42.0f;
	const float MaxRadius = 116.0f;
	const FPaintGeometry PaintGeo = AllottedGeometry.ToPaintGeometry();
	const uint32 BandLayer = static_cast<uint32>(BaseLayer + 1);
	const uint32 MarkerLayer = static_cast<uint32>(BaseLayer + 2);
	const uint32 RingLayer = static_cast<uint32>(BaseLayer + 3);
	const uint32 LabelLayer = static_cast<uint32>(BaseLayer + 4);

	const double WindowScale = FBattleBeatJudge::WindowMultiplier(CachedTiming);
	const float PixelsPerSecond = (MaxRadius - TargetRadius) / static_cast<float>(FBattlePromptMath::RingLeadTime);

	// Draw prompt caption above the ring
	const FPaintGeometry PromptTextGeo = AllottedGeometry.ToPaintGeometry(
		FVector2f(260.0f, 26.0f),
		FSlateLayoutTransform(FVector2f(Center.X - 104.0f, 6.0f)));
	FSlateDrawElement::MakeText(
		OutDrawElements,
		LabelLayer,
		PromptTextGeo,
		BattleText::Get(TEXT("Prompt_Strike")),
		BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true),
		ESlateDrawEffect::None,
		BattleUIStyle::TextColor());

	for (int32 BeatIndex = CachedBeats.Num() - 1; BeatIndex >= CachedCurrentBeat; --BeatIndex)
	{
		const FBeatDefinition& Beat = CachedBeats[BeatIndex];
		const double GoodScaled = Beat.GoodWindow * WindowScale;
		const double TimeToTarget = Beat.TargetTime - CachedDisplayTime;
		if (!FBattlePromptMath::IsRingVisible(TimeToTarget, GoodScaled))
		{
			continue;
		}

		const bool bIsCounter = (BeatIndex == CachedCounterBeat);
		const bool bIsCurrent = (BeatIndex == CachedCurrentBeat);
		const float AlphaScale = bIsCurrent ? 1.0f : 0.45f;
		FLinearColor Accent = bIsCounter ? BattleUIStyle::CounterColor() : BattleUIStyle::PartyColor();
		Accent.A *= AlphaScale;

		// Faint Good-window tolerance band around TargetRadius
		if (bIsCurrent)
		{
			const float BandOuter = TargetRadius + FMath::Clamp(static_cast<float>(GoodScaled) * PixelsPerSecond, 6.0f, 24.0f);
			FLinearColor FaintBand = bIsCounter ? BattleUIStyle::CounterColor() : BattleUIStyle::GoodColor();
			FaintBand.A = 0.22f;
			if (bIsCounter)
			{
				BattleUIStyle::DrawDiamond(OutDrawElements, BandLayer, PaintGeo, Center, BandOuter, FaintBand, 6.0f);
			}
			else
			{
				BattleUIStyle::DrawCircle(OutDrawElements, BandLayer, PaintGeo, Center, BandOuter, FaintBand, 6.0f);
			}

			// Target marker
			FLinearColor TargetColor = bIsCounter ? BattleUIStyle::CounterColor() : BattleUIStyle::PerfectColor();
			if (bIsCounter)
			{
				BattleUIStyle::DrawDiamond(OutDrawElements, MarkerLayer, PaintGeo, Center, TargetRadius, TargetColor, 3.0f);
				BattleUIStyle::DrawExclamation(OutDrawElements, MarkerLayer, PaintGeo, Center, 14.0f, TargetColor, 3.5f);
			}
			else
			{
				BattleUIStyle::DrawCircle(OutDrawElements, MarkerLayer, PaintGeo, Center, TargetRadius, TargetColor, 2.8f);
			}
		}

		const float CurrentRadius = FBattlePromptMath::RingRadius(TimeToTarget, TargetRadius, MaxRadius);
		const float RingThickness = bIsCurrent ? 3.5f : 2.0f;
		if (bIsCounter)
		{
			BattleUIStyle::DrawDiamond(OutDrawElements, RingLayer, PaintGeo, Center, CurrentRadius, Accent, RingThickness);
		}
		else
		{
			BattleUIStyle::DrawCircle(OutDrawElements, RingLayer, PaintGeo, Center, CurrentRadius, Accent, RingThickness);
		}
	}

	// Beat progress pips along the bottom
	const int32 TotalBeats = CachedBeats.Num();
	const float PipSpacing = 18.0f;
	const float StartX = Center.X - 0.5f * static_cast<float>(FMath::Max(0, TotalBeats - 1)) * PipSpacing;
	const float PipY = LocalSize.Y - 14.0f;
	for (int32 BeatIndex = 0; BeatIndex < TotalBeats; ++BeatIndex)
	{
		const FVector2f PipCenter(StartX + static_cast<float>(BeatIndex) * PipSpacing, PipY);
		const bool bLanded = (BeatIndex < CachedCurrentBeat);
		const bool bCounterPip = (BeatIndex == CachedCounterBeat);
		const FLinearColor PipColor = bLanded
			? BattleUIStyle::PerfectColor()
			: (bCounterPip ? BattleUIStyle::CounterColor() : BattleUIStyle::MutedTextColor());
		if (bCounterPip)
		{
			BattleUIStyle::DrawDiamond(OutDrawElements, LabelLayer, PaintGeo, PipCenter, 5.0f, PipColor, bLanded ? 3.0f : 1.8f);
		}
		else
		{
			BattleUIStyle::DrawCircle(OutDrawElements, LabelLayer, PaintGeo, PipCenter, 4.5f, PipColor, bLanded ? 3.0f : 1.8f, 16);
		}
	}

	return static_cast<int32>(LabelLayer);
}
