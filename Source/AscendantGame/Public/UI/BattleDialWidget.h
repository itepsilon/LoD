#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "BattleTypes.h"
#include "BattleDialWidget.generated.h"

class FAscendedStrikeRun;

/**
 * Custom-painted Ascended Strike dial prompt.
 * Draws the circular track, Timing-Assist-scaled hit zones, sweeping needle, and hit pips.
 */
UCLASS(meta=(DisableNativeTick))
class ASCENDANTGAME_API UBattleDialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;
	void SetState(const FAscendedStrikeRun* Run, double DisplayTime);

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
	TArray<FDialZone> CachedZones;
	double CachedZoneScale = 1.0;
	double CachedNeedlePosition = 0.0;
	int32 CachedHits = 0;
	int32 CachedMaxPresses = 0;
};
