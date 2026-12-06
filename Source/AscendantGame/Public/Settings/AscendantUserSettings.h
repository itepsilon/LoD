#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BattleTypes.h"
#include "AscendantUserSettings.generated.h"

UCLASS(Config=GameUserSettings, configdonotcheckdefaults)
class ASCENDANTGAME_API UAscendantUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MaxLatencyOffsetMs = 100.0f;

	/** GEngine's settings object cast to this class; nullptr if unavailable. */
	static UAscendantUserSettings* Get();

	float GetInputLatencyOffsetMs() const;
	void SetInputLatencyOffsetMs(float InMilliseconds); // clamps, rounds to whole ms
	bool IsTimingAssistEnabled() const;
	void SetTimingAssistEnabled(bool bInEnabled);
	bool IsAutoStrikeEnabled() const;
	void SetAutoStrikeEnabled(bool bInEnabled);

	FBattleSettings MakeBattleSettings(int32 InSeed) const;
	static FBattleSettings MakeBattleSettingsFrom(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, int32 InSeed);

private:
	static float SanitizeLatencyOffsetMs(float InMilliseconds);

	UPROPERTY(Config) float InputLatencyOffsetMs = 0.0f;
	UPROPERTY(Config) bool bTimingAssist = false;
	UPROPERTY(Config) bool bAutoStrike = false;
};
