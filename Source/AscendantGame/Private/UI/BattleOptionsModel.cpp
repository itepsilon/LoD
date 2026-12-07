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

EAscendCinematicMode FBattleOptionsModel::SanitizeAscendCinematicMode(EAscendCinematicMode InMode)
{
	return (static_cast<uint8>(InMode) <= static_cast<uint8>(EAscendCinematicMode::Off))
		? InMode
		: EAscendCinematicMode::Full;
}

void FBattleOptionsModel::Open(
	float InLatencyOffsetMs,
	bool bInTimingAssist,
	bool bInAutoStrike,
	bool bInAudioBeatGuide,
	int32 InMusicVolumePercent,
	int32 InSfxVolumePercent,
	EAscendCinematicMode InAscendCinematicMode,
	bool bInCanRetreatToCamp)
{
	SelectedIndex = 0;
	bCanRetreatToCamp = bInCanRetreatToCamp;
	LatencyOffsetMs = SanitizeLatencyMs(InLatencyOffsetMs);
	bTimingAssist = bInTimingAssist;
	bAutoStrike = bInAutoStrike;
	bAudioBeatGuide = bInAudioBeatGuide;
	AscendCinematicMode = SanitizeAscendCinematicMode(InAscendCinematicMode);
	MusicVolumePercent = SanitizeVolumePercent(InMusicVolumePercent);
	SfxVolumePercent = SanitizeVolumePercent(InSfxVolumePercent);

	InitialLatencyOffsetMs = LatencyOffsetMs;
	bInitialTimingAssist = bTimingAssist;
	bInitialAutoStrike = bAutoStrike;
	bInitialAudioBeatGuide = bAudioBeatGuide;
	InitialAscendCinematicMode = AscendCinematicMode;
	InitialMusicVolumePercent = MusicVolumePercent;
	InitialSfxVolumePercent = SfxVolumePercent;
}

bool FBattleOptionsModel::IsRowEnabled(int32 InRowIndex) const
{
	if (InRowIndex < 0 || InRowIndex >= NumRows)
	{
		return false;
	}
	if (static_cast<EBattleOptionRow>(InRowIndex) == EBattleOptionRow::RetreatToCamp)
	{
		return bCanRetreatToCamp;
	}
	return true;
}

void FBattleOptionsModel::MoveSelection(int32 Delta)
{
	if (Delta == 0)
	{
		return;
	}

	int32 Current = FMath::Clamp(SelectedIndex, 0, NumRows - 1);
	const int32 Direction = (Delta > 0) ? 1 : -1;
	const int32 Steps = FMath::Abs(Delta);

	for (int32 Step = 0; Step < Steps; ++Step)
	{
		for (int32 Attempt = 0; Attempt < NumRows; ++Attempt)
		{
			Current = (Current + Direction + NumRows) % NumRows;
			if (IsRowEnabled(Current))
			{
				break;
			}
		}
	}
	SelectedIndex = Current;
}

void FBattleOptionsModel::SelectIndex(int32 InRowIndex)
{
	if (IsRowEnabled(InRowIndex))
	{
		SelectedIndex = InRowIndex;
	}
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
	case EBattleOptionRow::AscendCinematics:
		AscendCinematicMode = static_cast<EAscendCinematicMode>((static_cast<int32>(AscendCinematicMode) + StepSign + 3) % 3);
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
	case EBattleOptionRow::RetreatToCamp:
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
	case EBattleOptionRow::AscendCinematics:
		AscendCinematicMode = static_cast<EAscendCinematicMode>((static_cast<int32>(AscendCinematicMode) + 1) % 3);
		return EBattleOptionsAction::None;
	case EBattleOptionRow::MusicVolume:
	case EBattleOptionRow::SfxVolume:
	case EBattleOptionRow::LatencyOffset:
		return EBattleOptionsAction::None;
	case EBattleOptionRow::Calibrate:
		return EBattleOptionsAction::OpenCalibration;
	case EBattleOptionRow::RetreatToCamp:
		return bCanRetreatToCamp ? EBattleOptionsAction::RetreatToCamp : EBattleOptionsAction::None;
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

void FBattleOptionsModel::SetAscendCinematicMode(EAscendCinematicMode InMode)
{
	AscendCinematicMode = SanitizeAscendCinematicMode(InMode);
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
		|| AscendCinematicMode != InitialAscendCinematicMode
		|| MusicVolumePercent != InitialMusicVolumePercent
		|| SfxVolumePercent != InitialSfxVolumePercent;
}
