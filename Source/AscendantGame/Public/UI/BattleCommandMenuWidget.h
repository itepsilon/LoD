#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "UI/BattleCommandMenuModel.h"
#include "BattleCommandMenuWidget.generated.h"

class UBorder;
class UTextBlock;
class UVerticalBox;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnBattleMenuIndexClicked, int32);

UENUM()
enum class EBattleMarkerShape : uint8
{
	None,
	Square,
	Diamond,
	RightTriangle
};

/** Small vector-painted glyph widget so chips and selection cursors never rely on color alone. */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleShapeMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetMarker(EBattleMarkerShape InShape, const FLinearColor& InColor, float InDesiredSize = 14.0f);

protected:
	virtual void NativeOnInitialized() override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	EBattleMarkerShape Shape = EBattleMarkerShape::None;
	FLinearColor MarkerColor = FLinearColor::White;
	float MarkerSize = 14.0f;
};

/** Non-focusable UMG button that forwards mouse/touch clicks with a bound row index. */
UCLASS()
class ASCENDANTGAME_API UBattleClickButton : public UButton
{
	GENERATED_BODY()

public:
	UBattleClickButton();

	void BindClickIndex(int32 InIndex);
	int32 GetClickIndex() const { return ClickIndex; }

	FOnBattleMenuIndexClicked OnIndexClicked;

private:
	UFUNCTION()
	void HandleButtonClicked();

	int32 ClickIndex = INDEX_NONE;
};

/**
 * Command and target selection list built in C++.
 * Supports gamepad/keyboard selection highlights and mouse/touch clicks without taking Slate focus.
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleCommandMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void ShowModel(
		const FBattleCommandMenuModel& Model,
		TFunctionRef<FText(int32)> NameOf,
		TFunction<FText(FName)> ItemNameOf = {},
		TFunction<FText(FName)> SpellNameOf = {});

	FOnBattleMenuIndexClicked OnIndexClicked;

protected:
	virtual void NativeOnInitialized() override;

private:
	static constexpr int32 MaxMenuRows = 8;

	struct FMenuRowWidgets
	{
		TObjectPtr<UBattleClickButton> Button;
		TObjectPtr<UBattleShapeMarkerWidget> CursorMarker;
		TObjectPtr<UTextBlock> Label;
	};

	void HandleRowClicked(int32 RowIndex);

	UPROPERTY(Transient)
	TObjectPtr<UBorder> RootBorder;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PromptTitle;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> RowsBox;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HintFooter;

	TArray<FMenuRowWidgets> Rows;
};
