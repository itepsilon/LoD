#pragma once

#include "CoreMinimal.h"

enum class EBattleOptionRow : uint8
{
	TimingAssist,
	AutoStrike,
	AudioBeatGuide,
	MusicVolume,
	SfxVolume,
	LatencyOffset,
	Calibrate,
	Close
};

enum class EBattleOptionsAction : uint8
{
	None,
	OpenCalibration,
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
		int32 InSfxVolumePercent = 85);
	void MoveSelection(int32 Delta);
	void Adjust(int32 Direction);
	EBattleOptionsAction Confirm();
	void SetLatencyOffsetMs(float InMilliseconds);
	void SetMusicVolumePercent(int32 InPercent);
	void SetSfxVolumePercent(int32 InPercent);

	EBattleOptionRow GetSelectedRow() const;
	int32 GetSelectedIndex() const { return SelectedIndex; }
	float GetLatencyOffsetMs() const { return LatencyOffsetMs; }
	bool IsTimingAssistEnabled() const { return bTimingAssist; }
	bool IsAutoStrikeEnabled() const { return bAutoStrike; }
	bool IsAudioBeatGuideEnabled() const { return bAudioBeatGuide; }
	int32 GetMusicVolumePercent() const { return MusicVolumePercent; }
	int32 GetSfxVolumePercent() const { return SfxVolumePercent; }
	bool IsDirty() const;

private:
	static constexpr int32 NumRows = 8;
	static float SanitizeLatencyMs(float InMilliseconds);
	static int32 SanitizeVolumePercent(int32 InPercent);

	int32 SelectedIndex = 0;
	float LatencyOffsetMs = 0.0f;
	bool bTimingAssist = false;
	bool bAutoStrike = false;
	bool bAudioBeatGuide = true;
	int32 MusicVolumePercent = 70;
	int32 SfxVolumePercent = 85;

	float InitialLatencyOffsetMs = 0.0f;
	bool bInitialTimingAssist = false;
	bool bInitialAutoStrike = false;
	bool bInitialAudioBeatGuide = true;
	int32 InitialMusicVolumePercent = 70;
	int32 InitialSfxVolumePercent = 85;
};
