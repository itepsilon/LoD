#include "UI/BattleDialWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Spacer.h"
#include "Rendering/DrawElements.h"
#include "BattleAscendedStrike.h"
#include "UI/BattlePromptMath.h"
#include "UI/BattleText.h"
#include "UI/BattleUIStyle.h"

bool UBattleDialWidget::Initialize()
{
	const bool bSuperOk = Super::Initialize();
	if (bSuperOk && !HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) && (!WidgetTree || !WidgetTree->RootWidget))
	{
		NativeOnInitialized();
	}
	return bSuperOk;
}

void UBattleDialWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(false);
	SetMinimumDesiredSize(FVector2D(280.0, 300.0));

	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"), RF_Transient);
	}
	if (WidgetTree->RootWidget)
	{
		return;
	}

	SetVisibility(ESlateVisibility::HitTestInvisible);
	USpacer* RootSpacer = WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass(), TEXT("DialSpacer"));
	RootSpacer->SetSize(FVector2D(280.0, 300.0));
	WidgetTree->RootWidget = RootSpacer;
}

void UBattleDialWidget::SetState(const FAscendedStrikeRun* Run, double DisplayTime)
{
	if (!Run || Run->IsFinished())
	{
		bHasActiveRun = false;
		CachedZones.Reset();
		Invalidate(EInvalidateWidgetReason::Paint);
		return;
	}

	bHasActiveRun = true;
	CachedZones.Reset();
	CachedZones.Append(Run->GetDefinition().Zones);
	CachedZoneScale = Run->ZoneScale();
	CachedNeedlePosition = Run->NeedlePosition(DisplayTime);
	CachedHits = Run->NumHits();
	CachedMaxPresses = Run->GetDefinition().MaxPresses;
	Invalidate(EInvalidateWidgetReason::Paint);
}

int32 UBattleDialWidget::NativePaint(
	const FPaintArgs& Args,
	const FGeometry& AllottedGeometry,
	const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements,
	int32 LayerId,
	const FWidgetStyle& InWidgetStyle,
	bool bParentEnabled) const
{
	const int32 BaseLayer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	if (!bHasActiveRun)
	{
		return BaseLayer;
	}

	const FVector2f LocalSize(AllottedGeometry.GetLocalSize());
	const FVector2f Center(LocalSize.X * 0.5f, LocalSize.Y * 0.50f);
	const float DialRadius = 92.0f;
	const FPaintGeometry PaintGeo = AllottedGeometry.ToPaintGeometry();
	const uint32 TrackLayer = static_cast<uint32>(BaseLayer + 1);
	const uint32 ZoneLayer = static_cast<uint32>(BaseLayer + 2);
	const uint32 NeedleLayer = static_cast<uint32>(BaseLayer + 3);
	const uint32 TextLayer = static_cast<uint32>(BaseLayer + 4);

	// Title prompt
	const FPaintGeometry TitleGeo = AllottedGeometry.ToPaintGeometry(
		FVector2f(260.0f, 26.0f),
		FSlateLayoutTransform(FVector2f(Center.X - 104.0f, 6.0f)));
	FSlateDrawElement::MakeText(
		OutDrawElements,
		TextLayer,
		TitleGeo,
		BattleText::Get(TEXT("Prompt_Strike")),
		BattleUIStyle::Font(BattleUIStyle::FontSizeHeading, true),
		ESlateDrawEffect::None,
		BattleUIStyle::PerfectColor());

	// Base dial circle
	BattleUIStyle::DrawCircle(OutDrawElements, TrackLayer, PaintGeo, Center, DialRadius, BattleUIStyle::MutedTextColor(), 3.0f, 64);

	// Highlighted zones with radial tick end-caps so zones are readable by shape as well as color
	for (const FDialZone& Zone : CachedZones)
	{
		double ArcStart = 0.0;
		double ArcEnd = 0.0;
		FBattlePromptMath::ZoneArc(Zone.Start, Zone.End, CachedZoneScale, ArcStart, ArcEnd);
		BattleUIStyle::DrawArc(OutDrawElements, ZoneLayer, PaintGeo, Center, DialRadius, ArcStart, ArcEnd, BattleUIStyle::PerfectColor(), 8.0f, 24);

		const double Endpoints[2] = { ArcStart, ArcEnd };
		for (const double Rev : Endpoints)
		{
			const float Angle = static_cast<float>(Rev * UE_TWO_PI);
			const FVector2f Dir(FMath::Sin(Angle), -FMath::Cos(Angle));
			TArray<FVector2f> CapTick = {
				Center + Dir * (DialRadius - 9.0f),
				Center + Dir * (DialRadius + 9.0f)
			};
			FSlateDrawElement::MakeLines(OutDrawElements, ZoneLayer, PaintGeo, MoveTemp(CapTick), ESlateDrawEffect::None, BattleUIStyle::TextColor(), true, 2.2f);
		}
	}

	// Sweeping needle + center hub
	const float AngleRad = FMath::DegreesToRadians(FBattlePromptMath::NeedleAngleDegrees(CachedNeedlePosition));
	const FVector2f NeedleDir(FMath::Sin(AngleRad), -FMath::Cos(AngleRad));
	TArray<FVector2f> NeedlePoints = {
		Center,
		Center + NeedleDir * (DialRadius + 8.0f)
	};
	FSlateDrawElement::MakeLines(OutDrawElements, NeedleLayer, PaintGeo, MoveTemp(NeedlePoints), ESlateDrawEffect::None, BattleUIStyle::TextColor(), true, 3.5f);
	BattleUIStyle::DrawCircle(OutDrawElements, NeedleLayer, PaintGeo, Center, 5.0f, BattleUIStyle::TextColor(), 3.0f, 16);

	// Hit pips + "{Hits} / {MaxPresses}" counter below dial
	const float PipSpacing = 20.0f;
	const float StartX = Center.X - 0.5f * static_cast<float>(FMath::Max(0, CachedMaxPresses - 1)) * PipSpacing;
	const float PipY = LocalSize.Y - 36.0f;
	for (int32 PipIndex = 0; PipIndex < CachedMaxPresses; ++PipIndex)
	{
		const FVector2f PipCenter(StartX + static_cast<float>(PipIndex) * PipSpacing, PipY);
		if (PipIndex < CachedHits)
		{
			BattleUIStyle::DrawStar(OutDrawElements, TextLayer, PaintGeo, PipCenter, 6.5f, BattleUIStyle::PerfectColor(), 2.2f);
		}
		else
		{
			BattleUIStyle::DrawCircle(OutDrawElements, TextLayer, PaintGeo, PipCenter, 5.0f, BattleUIStyle::MutedTextColor(), 1.8f, 16);
		}
	}

	const FText CounterLabel = BattleText::Format(
		TEXT("Label_DialHits"),
		{ FText::AsNumber(CachedHits), FText::AsNumber(CachedMaxPresses) });
	const FPaintGeometry CounterGeo = AllottedGeometry.ToPaintGeometry(
		FVector2f(120.0f, 22.0f),
		FSlateLayoutTransform(FVector2f(Center.X - 24.0f, LocalSize.Y - 22.0f)));
	FSlateDrawElement::MakeText(
		OutDrawElements,
		TextLayer,
		CounterGeo,
		CounterLabel,
		BattleUIStyle::Font(BattleUIStyle::FontSizeSmall, true),
		ESlateDrawEffect::None,
		BattleUIStyle::TextColor());

	return static_cast<int32>(TextLayer);
}
