#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/BattlePopupQueue.h"
#include "BattlePopupLayerWidget.generated.h"

/**
 * Full-screen world-projected popup layer.
 * Pairs every popup style with a distinct vector icon (star, circle, X, diamond, plus, square) next to colored text.
 */
UCLASS()
class ASCENDANTGAME_API UBattlePopupLayerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void AddPopup(const FText& Text, const FVector& WorldLocation, EBattlePopupStyle Style);
	const FBattlePopupQueue& GetQueue() const { return Queue; }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(
		const FPaintArgs& Args,
		const FGeometry& AllottedGeometry,
		const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements,
		int32 LayerId,
		const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;

private:
	FBattlePopupQueue Queue;
};
