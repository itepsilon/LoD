#include "UI/BattleOptionsModel.h"
#include "Settings/AscendantUserSettings.h"

float FBattleOptionsModel::SanitizeLatencyMs(float InMilliseconds)
{
	if (!FMath::IsFinite(InMilliseconds))
	{
		return 0.0f;
	}
	float Result = FMath::RoundToFloat(
		FMath::Clamp(InMilliseconds, -UAscendantUserSettings::MaxLatencyOffsetMs, UAscendantUserSettings::MaxLatencyOffsetMs));
	if (Result == 0.0f)
	{
		Result = 0.0f;
	}
	return Result;
}

int32 FBattleOptionsModel::SanitizeVolumePercent(int32 InPercent)
{
	return FMath::Clamp(InPercent, 0, 100);
}

void FBattleOptionsModel::Open(
	float InLatencyOffsetMs,
	bool bInTimingAssist,
	bool bInAutoStrike,
	bool bInAudioBeatGuide,
	int32 InMusicVolumePercent,
	int32 InSfxVolumePercent)
{
	SelectedIndex = 0;
	LatencyOffsetMs = SanitizeLatencyMs(InLatencyOffsetMs);
	bTimingAssist = bInTimingAssist;
	bAutoStrike = bInAutoStrike;
	bAudioBeatGuide = bInAudioBeatGuide;
	MusicVolumePercent = SanitizeVolumePercent(InMusicVolumePercent);
	SfxVolumePercent = SanitizeVolumePercent(InSfxVolumePercent);

	InitialLatencyOffsetMs = LatencyOffsetMs;
	bInitialTimingAssist = bTimingAssist;
	bInitialAutoStrike = bAutoStrike;
	bInitialAudioBeatGuide = bAudioBeatGuide;
	InitialMusicVolumePercent = MusicVolumePercent;
	InitialSfxVolumePercent = SfxVolumePercent;
}

void FBattleOptionsModel::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}
	SelectedIndex = ((SelectedIndex + (Delta % NumRows)) + NumRows) % NumRows;
}

void FBattleOptionsModel::Adjust(int32 Direction)
{
	if (Direction == 0)
	{
		return;
	}

	const int32 StepSign = (Direction > 0) ? 1 : -1;
	switch (GetSelectedRow())
	{
	case EBattleOptionRow::TimingAssist:
		bTimingAssist = !bTimingAssist;
		break;
	case EBattleOptionRow::AutoStrike:
		bAutoStrike = !bAutoStrike;
		break;
	case EBattleOptionRow::AudioBeatGuide:
		bAudioBeatGuide = !bAudioBeatGuide;
		break;
	case EBattleOptionRow::MusicVolume:
		SetMusicVolumePercent(MusicVolumePercent + StepSign * VolumeStepPercent);
		break;
	case EBattleOptionRow::SfxVolume:
		SetSfxVolumePercent(SfxVolumePercent + StepSign * VolumeStepPercent);
		break;
	case EBattleOptionRow::LatencyOffset:
		SetLatencyOffsetMs(LatencyOffsetMs + static_cast<float>(StepSign) * LatencyStepMs);
		break;
	case EBattleOptionRow::Calibrate:
	case EBattleOptionRow::Close:
		break;
	}
}

EBattleOptionsAction FBattleOptionsModel::Confirm()
{
	switch (GetSelectedRow())
	{
	case EBattleOptionRow::TimingAssist:
		bTimingAssist = !bTimingAssist;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::AutoStrike:
		bAutoStrike = !bAutoStrike;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::AudioBeatGuide:
		bAudioBeatGuide = !bAudioBeatGuide;
		return EBattleOptionsAction::None;
	case EBattleOptionRow::MusicVolume:
	case EBattleOptionRow::SfxVolume:
	case EBattleOptionRow::LatencyOffset:
		return EBattleOptionsAction::None;
	case EBattleOptionRow::Calibrate:
		return EBattleOptionsAction::OpenCalibration;
	case EBattleOptionRow::Close:
		return EBattleOptionsAction::Close;
	}
	return EBattleOptionsAction::None;
}

void FBattleOptionsModel::SetLatencyOffsetMs(float InMilliseconds)
{
	LatencyOffsetMs = SanitizeLatencyMs(InMilliseconds);
}

void FBattleOptionsModel::SetMusicVolumePercent(int32 InPercent)
{
	MusicVolumePercent = SanitizeVolumePercent(InPercent);
}

void FBattleOptionsModel::SetSfxVolumePercent(int32 InPercent)
{
	SfxVolumePercent = SanitizeVolumePercent(InPercent);
}

EBattleOptionRow FBattleOptionsModel::GetSelectedRow() const
{
	return static_cast<EBattleOptionRow>(FMath::Clamp(SelectedIndex, 0, NumRows - 1));
}

bool FBattleOptionsModel::IsDirty() const
{
	return !FMath::IsNearlyEqual(LatencyOffsetMs, InitialLatencyOffsetMs, 1e-3f)
		|| bTimingAssist != bInitialTimingAssist
		|| bAutoStrike != bInitialAutoStrike
		|| bAudioBeatGuide != bInitialAudioBeatGuide
		|| MusicVolumePercent != InitialMusicVolumePercent
		|| SfxVolumePercent != InitialSfxVolumePercent;
}
