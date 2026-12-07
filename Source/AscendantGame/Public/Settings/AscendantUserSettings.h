#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "BattleTypes.h"
#include "AscendantUserSettings.generated.h"

UENUM(BlueprintType)
enum class EAscendCinematicMode : uint8
{
	Full,
	Short,
	Off
};

UCLASS(Config=GameUserSettings, configdonotcheckdefaults)
class ASCENDANTGAME_API UAscendantUserSettings : public UGameUserSettings
{
	GENERATED_BODY()

public:
	static constexpr float MaxLatencyOffsetMs = 100.0f;
	static constexpr int32 DefaultMusicVolumePercent = 70;
	static constexpr int32 DefaultSfxVolumePercent = 85;

	/** GEngine's settings object cast to this class; nullptr if unavailable. */
	static UAscendantUserSettings* Get();

	virtual void SetToDefaults() override;

	float GetInputLatencyOffsetMs() const;
	void SetInputLatencyOffsetMs(float InMilliseconds); // clamps, rounds to whole ms
	bool IsTimingAssistEnabled() const;
	void SetTimingAssistEnabled(bool bInEnabled);
	bool IsAutoStrikeEnabled() const;
	void SetAutoStrikeEnabled(bool bInEnabled);

	int32 GetMusicVolumePercent() const;
	void SetMusicVolumePercent(int32 InPercent);
	float GetMusicVolumeNormalized() const;

	int32 GetSfxVolumePercent() const;
	void SetSfxVolumePercent(int32 InPercent);
	float GetSfxVolumeNormalized() const;

	bool IsAudioBeatGuideEnabled() const;
	void SetAudioBeatGuideEnabled(bool bInEnabled);

	EAscendCinematicMode GetAscendCinematicMode() const;
	void SetAscendCinematicMode(EAscendCinematicMode InMode);

	FBattleSettings MakeBattleSettings(int32 InSeed) const;
	static FBattleSettings MakeBattleSettingsFrom(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, int32 InSeed);

private:
	static float SanitizeLatencyOffsetMs(float InMilliseconds);
	static int32 SanitizeVolumePercent(int32 InPercent);
	static EAscendCinematicMode SanitizeAscendCinematicMode(EAscendCinematicMode InMode);

	UPROPERTY(Config) float InputLatencyOffsetMs = 0.0f;
	UPROPERTY(Config) bool bTimingAssist = false;
	UPROPERTY(Config) bool bAutoStrike = false;
	UPROPERTY(Config) int32 MusicVolumePercent = DefaultMusicVolumePercent;
	UPROPERTY(Config) int32 SfxVolumePercent = DefaultSfxVolumePercent;
	UPROPERTY(Config) bool bAudioBeatGuide = true;
	UPROPERTY(Config) EAscendCinematicMode AscendCinematicMode = EAscendCinematicMode::Full;
};
