#pragma once

#include "CoreMinimal.h"
#include "Settings/AscendantUserSettings.h"

enum class EBattleOptionRow : uint8
{
	TimingAssist,
	AutoStrike,
	AudioBeatGuide,
	AscendCinematics,
	MusicVolume,
	SfxVolume,
	LatencyOffset,
	Calibrate,
	RetreatToCamp,
	Close
};

enum class EBattleOptionsAction : uint8
{
	None,
	OpenCalibration,
	RetreatToCamp,
	Close
};

class ASCENDANTGAME_API FBattleOptionsModel
{
public:
	static constexpr float LatencyStepMs = 5.0f;
	static constexpr int32 VolumeStepPercent = 5;

	void Open(
		float InLatencyOffsetMs,
		bool bInTimingAssist,
		bool bInAutoStrike,
		bool bInAudioBeatGuide = true,
		int32 InMusicVolumePercent = 70,
		int32 InSfxVolumePercent = 85,
		EAscendCinematicMode InAscendCinematicMode = EAscendCinematicMode::Full,
		bool bInCanRetreatToCamp = false);
	void MoveSelection(int32 Delta);
	void SelectIndex(int32 InRowIndex);
	void Adjust(int32 Direction);
	EBattleOptionsAction Confirm();
	void SetLatencyOffsetMs(float InMilliseconds);
	void SetMusicVolumePercent(int32 InPercent);
	void SetSfxVolumePercent(int32 InPercent);
	void SetAscendCinematicMode(EAscendCinematicMode InMode);

	EBattleOptionRow GetSelectedRow() const;
	int32 GetSelectedIndex() const { return SelectedIndex; }
	bool IsRowEnabled(int32 InRowIndex) const;
	bool CanRetreatToCamp() const { return bCanRetreatToCamp; }
	float GetLatencyOffsetMs() const { return LatencyOffsetMs; }
	bool IsTimingAssistEnabled() const { return bTimingAssist; }
	bool IsAutoStrikeEnabled() const { return bAutoStrike; }
	bool IsAudioBeatGuideEnabled() const { return bAudioBeatGuide; }
	EAscendCinematicMode GetAscendCinematicMode() const { return AscendCinematicMode; }
	int32 GetMusicVolumePercent() const { return MusicVolumePercent; }
	int32 GetSfxVolumePercent() const { return SfxVolumePercent; }
	bool IsDirty() const;

private:
	static constexpr int32 NumRows = 10;
	static float SanitizeLatencyMs(float InMilliseconds);
	static int32 SanitizeVolumePercent(int32 InPercent);
	static EAscendCinematicMode SanitizeAscendCinematicMode(EAscendCinematicMode InMode);

	int32 SelectedIndex = 0;
	bool bCanRetreatToCamp = false;
	float LatencyOffsetMs = 0.0f;
	bool bTimingAssist = false;
	bool bAutoStrike = false;
	bool bAudioBeatGuide = true;
	EAscendCinematicMode AscendCinematicMode = EAscendCinematicMode::Full;
	int32 MusicVolumePercent = 70;
	int32 SfxVolumePercent = 85;

	float InitialLatencyOffsetMs = 0.0f;
	bool bInitialTimingAssist = false;
	bool bInitialAutoStrike = false;
	bool bInitialAudioBeatGuide = true;
	EAscendCinematicMode InitialAscendCinematicMode = EAscendCinematicMode::Full;
	int32 InitialMusicVolumePercent = 70;
	int32 InitialSfxVolumePercent = 85;
};
