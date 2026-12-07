#pragma once

#include "CoreMinimal.h"
#include "BattleElements.h"
#include "Brushes/SlateColorBrush.h"
#include "Fonts/SlateFontInfo.h"
#include "Layout/Geometry.h"
#include "Layout/Margin.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateColor.h"
#include "Styling/SlateTypes.h"

/**
 * Shared palette, typography, widget styles, and vector shape helpers for the battle UI.
 * Every prompt/chip pairs shape with color so readability never depends on color alone.
 */
namespace BattleUIStyle
{
	inline constexpr int32 FontSizeSmall = 11;
	inline constexpr int32 FontSizeBody = 14;
	inline constexpr int32 FontSizeHeading = 18;
	inline constexpr int32 FontSizeTitle = 28;
	inline constexpr int32 FontSizePopup = 16;

	inline constexpr FLinearColor PartyColor() { return FLinearColor(0.22f, 0.68f, 0.96f, 1.0f); }
	inline constexpr FLinearColor EnemyColor() { return FLinearColor(0.92f, 0.32f, 0.28f, 1.0f); }
	inline constexpr FLinearColor PerfectColor() { return FLinearColor(0.98f, 0.82f, 0.22f, 1.0f); }
	inline constexpr FLinearColor GoodColor() { return FLinearColor(0.30f, 0.86f, 0.52f, 1.0f); }
	inline constexpr FLinearColor MissColor() { return FLinearColor(0.62f, 0.64f, 0.68f, 1.0f); }
	inline constexpr FLinearColor CounterColor() { return FLinearColor(1.0f, 0.36f, 0.16f, 1.0f); }
	inline constexpr FLinearColor HealColor() { return FLinearColor(0.32f, 0.92f, 0.58f, 1.0f); }
	inline constexpr FLinearColor SpiritColor() { return FLinearColor(0.66f, 0.44f, 0.98f, 1.0f); }
	inline constexpr FLinearColor MPColor() { return FLinearColor(0.24f, 0.56f, 0.98f, 1.0f); }
	inline constexpr FLinearColor WeakColor() { return FLinearColor(1.0f, 0.42f, 0.16f, 1.0f); }
	inline constexpr FLinearColor ResistColor() { return FLinearColor(0.48f, 0.68f, 0.90f, 1.0f); }
	inline constexpr FLinearColor StatusColor() { return FLinearColor(0.84f, 0.62f, 1.0f, 1.0f); }
	inline constexpr FLinearColor PanelColor() { return FLinearColor(0.04f, 0.05f, 0.08f, 0.86f); }
	inline constexpr FLinearColor ModalBackdropColor() { return FLinearColor(0.01f, 0.01f, 0.02f, 0.72f); }
	inline constexpr FLinearColor RowNormalColor() { return FLinearColor(0.09f, 0.11f, 0.16f, 0.92f); }
	inline constexpr FLinearColor RowSelectedColor() { return FLinearColor(0.18f, 0.34f, 0.54f, 0.98f); }
	inline constexpr FLinearColor RowHoveredColor() { return FLinearColor(0.15f, 0.26f, 0.42f, 0.96f); }
	inline constexpr FLinearColor BarBackgroundColor() { return FLinearColor(0.08f, 0.09f, 0.12f, 0.95f); }
	inline constexpr FLinearColor TextColor() { return FLinearColor(0.95f, 0.96f, 0.98f, 1.0f); }
	inline constexpr FLinearColor MutedTextColor() { return FLinearColor(0.72f, 0.76f, 0.82f, 1.0f); }
	inline constexpr FLinearColor DisabledColor() { return FLinearColor(0.42f, 0.44f, 0.48f, 0.85f); }

	inline FLinearColor ElementColor(EBattleElement InElement)
	{
		switch (InElement)
		{
		case EBattleElement::Ember:
			return FLinearColor(1.0f, 0.36f, 0.12f, 1.0f);
		case EBattleElement::Gale:
			return FLinearColor(0.26f, 0.92f, 0.76f, 1.0f);
		case EBattleElement::Stone:
			return FLinearColor(0.92f, 0.68f, 0.24f, 1.0f);
		case EBattleElement::Astral:
			return FLinearColor(1.0f, 0.90f, 0.42f, 1.0f);
		case EBattleElement::Eclipse:
			return FLinearColor(0.62f, 0.28f, 0.98f, 1.0f);
		case EBattleElement::None:
		default:
			return MutedTextColor();
		}
	}

	inline FSlateFontInfo Font(int32 Size, bool bBold = false)
	{
		const FFontOutlineSettings Outline(1, FLinearColor(0.0f, 0.0f, 0.0f, 0.8f));
		return FCoreStyle::GetDefaultFontStyle(bBold ? FName(TEXT("Bold")) : FName(TEXT("Regular")), static_cast<float>(Size), Outline);
	}

	inline FButtonStyle RowButtonStyle(bool bSelected, bool bEnabled)
	{
		const FLinearColor BaseFill = !bEnabled
			? FLinearColor(0.06f, 0.07f, 0.10f, 0.65f)
			: (bSelected ? RowSelectedColor() : RowNormalColor());
		const FLinearColor HoverFill = !bEnabled ? BaseFill : (bSelected ? RowSelectedColor() : RowHoveredColor());

		FButtonStyle Style = FButtonStyle::GetDefault();
		Style.SetNormal(FSlateColorBrush(BaseFill));
		Style.SetHovered(FSlateColorBrush(HoverFill));
		Style.SetPressed(FSlateColorBrush(RowSelectedColor()));
		Style.SetDisabled(FSlateColorBrush(FLinearColor(0.06f, 0.07f, 0.10f, 0.55f)));
		Style.SetNormalPadding(FMargin(10.0f, 6.0f));
		Style.SetPressedPadding(FMargin(10.0f, 6.0f));
		return Style;
	}

	inline FProgressBarStyle FlatBarStyle(const FLinearColor& Fill, const FLinearColor& Background = BarBackgroundColor())
	{
		FProgressBarStyle Style = FProgressBarStyle::GetDefault();
		Style.SetBackgroundImage(FSlateColorBrush(Background));
		Style.SetFillImage(FSlateColorBrush(Fill));
		Style.SetEnableFillAnimation(false);
		return Style;
	}

	inline void DrawCircle(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float Radius,
		const FLinearColor& Color,
		float Thickness = 2.0f,
		int32 Segments = 48)
	{
		if (Radius <= 0.0f || Segments < 3)
		{
			return;
		}

		TArray<FVector2f> Points;
		Points.Reserve(Segments + 1);
		for (int32 Step = 0; Step <= Segments; ++Step)
		{
			const float Angle = (static_cast<float>(Step) / static_cast<float>(Segments)) * UE_TWO_PI;
			Points.Emplace(Center.X + FMath::Sin(Angle) * Radius, Center.Y - FMath::Cos(Angle) * Radius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawArc(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float Radius,
		double StartRev,
		double EndRev,
		const FLinearColor& Color,
		float Thickness = 4.0f,
		int32 Segments = 28)
	{
		if (Radius <= 0.0f || EndRev <= StartRev || Segments < 2)
		{
			return;
		}

		TArray<FVector2f> Points;
		Points.Reserve(Segments + 1);
		for (int32 Step = 0; Step <= Segments; ++Step)
		{
			const double Alpha = static_cast<double>(Step) / static_cast<double>(Segments);
			const double Rev = FMath::Lerp(StartRev, EndRev, Alpha);
			const float Angle = static_cast<float>(Rev * UE_TWO_PI);
			Points.Emplace(Center.X + FMath::Sin(Angle) * Radius, Center.Y - FMath::Cos(Angle) * Radius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawDiamond(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfSize,
		const FLinearColor& Color,
		float Thickness = 2.0f)
	{
		TArray<FVector2f> Points = {
			FVector2f(Center.X, Center.Y - HalfSize),
			FVector2f(Center.X + HalfSize, Center.Y),
			FVector2f(Center.X, Center.Y + HalfSize),
			FVector2f(Center.X - HalfSize, Center.Y),
			FVector2f(Center.X, Center.Y - HalfSize)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawSquare(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfSize,
		const FLinearColor& Color,
		float Thickness = 2.0f)
	{
		TArray<FVector2f> Points = {
			FVector2f(Center.X - HalfSize, Center.Y - HalfSize),
			FVector2f(Center.X + HalfSize, Center.Y - HalfSize),
			FVector2f(Center.X + HalfSize, Center.Y + HalfSize),
			FVector2f(Center.X - HalfSize, Center.Y + HalfSize),
			FVector2f(Center.X - HalfSize, Center.Y - HalfSize)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawRightTriangle(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfSize,
		const FLinearColor& Color,
		float Thickness = 2.0f)
	{
		TArray<FVector2f> Points = {
			FVector2f(Center.X - HalfSize * 0.7f, Center.Y - HalfSize),
			FVector2f(Center.X + HalfSize * 0.9f, Center.Y),
			FVector2f(Center.X - HalfSize * 0.7f, Center.Y + HalfSize),
			FVector2f(Center.X - HalfSize * 0.7f, Center.Y - HalfSize)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawStar(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float OuterRadius,
		const FLinearColor& Color,
		float Thickness = 2.0f)
	{
		const float InnerRadius = OuterRadius * 0.45f;
		TArray<FVector2f> Points;
		Points.Reserve(11);
		for (int32 Vertex = 0; Vertex <= 10; ++Vertex)
		{
			const float Radius = (Vertex % 2 == 0) ? OuterRadius : InnerRadius;
			const float Angle = (static_cast<float>(Vertex) / 10.0f) * UE_TWO_PI;
			Points.Emplace(Center.X + FMath::Sin(Angle) * Radius, Center.Y - FMath::Cos(Angle) * Radius);
		}
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawCross(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfSize,
		const FLinearColor& Color,
		float Thickness = 2.5f)
	{
		TArray<FVector2f> DiagA = {
			FVector2f(Center.X - HalfSize, Center.Y - HalfSize),
			FVector2f(Center.X + HalfSize, Center.Y + HalfSize)
		};
		TArray<FVector2f> DiagB = {
			FVector2f(Center.X - HalfSize, Center.Y + HalfSize),
			FVector2f(Center.X + HalfSize, Center.Y - HalfSize)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(DiagA), ESlateDrawEffect::None, Color, true, Thickness);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(DiagB), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawPlus(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfSize,
		const FLinearColor& Color,
		float Thickness = 2.5f)
	{
		TArray<FVector2f> Horiz = {
			FVector2f(Center.X - HalfSize, Center.Y),
			FVector2f(Center.X + HalfSize, Center.Y)
		};
		TArray<FVector2f> Vert = {
			FVector2f(Center.X, Center.Y - HalfSize),
			FVector2f(Center.X, Center.Y + HalfSize)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Horiz), ESlateDrawEffect::None, Color, true, Thickness);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Vert), ESlateDrawEffect::None, Color, true, Thickness);
	}

	inline void DrawExclamation(
		FSlateWindowElementList& OutDrawElements,
		uint32 LayerId,
		const FPaintGeometry& PaintGeo,
		const FVector2f& Center,
		float HalfHeight,
		const FLinearColor& Color,
		float Thickness = 3.0f)
	{
		TArray<FVector2f> Stem = {
			FVector2f(Center.X, Center.Y - HalfHeight),
			FVector2f(Center.X, Center.Y + HalfHeight * 0.25f)
		};
		TArray<FVector2f> Dot = {
			FVector2f(Center.X, Center.Y + HalfHeight * 0.65f),
			FVector2f(Center.X, Center.Y + HalfHeight)
		};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Stem), ESlateDrawEffect::None, Color, true, Thickness);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, PaintGeo, MoveTemp(Dot), ESlateDrawEffect::None, Color, true, Thickness);
	}
}
