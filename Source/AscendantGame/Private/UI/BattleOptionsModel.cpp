#include "UI/BattleOptionsModel.h"
#include "Settings/AscendantUserSettings.h"

float FBattleOptionsModel::SanitizeLatencyMs(float Milliseconds)
{
	if (!FMath::IsFinite(Milliseconds))
	{
		return 0.0f;
	}
	float Result = FMath::RoundToFloat(
		FMath::Clamp(Milliseconds, -UAscendantUserSettings::MaxLatencyOffsetMs, UAscendantUserSettings::MaxLatencyOffsetMs));
	if (Result == 0.0f)
	{
		Result = 0.0f;
	}
	return Result;
}

void FBattleOptionsModel::Open(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike)
{
	SelectedIndex = 0;
	LatencyOffsetMs = SanitizeLatencyMs(InLatencyOffsetMs);
	bTimingAssist = bInTimingAssist;
	bAutoStrike = bInAutoStrike;

	InitialLatencyOffsetMs = LatencyOffsetMs;
	bInitialTimingAssist = bTimingAssist;
	bInitialAutoStrike = bAutoStrike;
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

	switch (GetSelectedRow())
	{
	case EBattleOptionRow::TimingAssist:
		bTimingAssist = !bTimingAssist;
		break;
	case EBattleOptionRow::AutoStrike:
		bAutoStrike = !bAutoStrike;
		break;
	case EBattleOptionRow::LatencyOffset:
		SetLatencyOffsetMs(LatencyOffsetMs + (Direction > 0 ? LatencyStepMs : -LatencyStepMs));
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
	case EBattleOptionRow::LatencyOffset:
		return EBattleOptionsAction::None;
	case EBattleOptionRow::Calibrate:
		return EBattleOptionsAction::OpenCalibration;
	case EBattleOptionRow::Close:
		return EBattleOptionsAction::Close;
	}
	return EBattleOptionsAction::None;
}

void FBattleOptionsModel::SetLatencyOffsetMs(float Milliseconds)
{
	LatencyOffsetMs = SanitizeLatencyMs(Milliseconds);
}

EBattleOptionRow FBattleOptionsModel::GetSelectedRow() const
{
	return static_cast<EBattleOptionRow>(FMath::Clamp(SelectedIndex, 0, NumRows - 1));
}

bool FBattleOptionsModel::IsDirty() const
{
	return !FMath::IsNearlyEqual(LatencyOffsetMs, InitialLatencyOffsetMs, 1e-3f)
		|| bTimingAssist != bInitialTimingAssist
		|| bAutoStrike != bInitialAutoStrike;
}
