#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleBeatJudge.h"
#include "BattleTypes.h"
#include "BattleChainRingWidget.generated.h"

class FChainStrikeRun;

/**
 * Custom-painted Chain Strike timing prompt.
 * Normal beats draw a circle (PartyColor); Counter Beats draw a diamond + exclamation mark (CounterColor).
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleChainRingWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetState(const FChainStrikeRun* Run, double DisplayTime);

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
	bool bHasActiveRun = false;
	TArray<FBeatDefinition> CachedBeats;
	FTimingSettings CachedTiming;
	int32 CachedCurrentBeat = 0;
	int32 CachedCounterBeat = INDEX_NONE;
	double CachedDisplayTime = 0.0;
};
