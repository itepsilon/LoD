#include "Settings/AscendantUserSettings.h"
#include "Engine/Engine.h"

UAscendantUserSettings* UAscendantUserSettings::Get()
{
	return GEngine ? Cast<UAscendantUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

float UAscendantUserSettings::GetInputLatencyOffsetMs() const
{
	return InputLatencyOffsetMs;
}

void UAscendantUserSettings::SetInputLatencyOffsetMs(float InMilliseconds)
{
	InputLatencyOffsetMs = SanitizeLatencyOffsetMs(InMilliseconds);
}

bool UAscendantUserSettings::IsTimingAssistEnabled() const
{
	return bTimingAssist;
}

void UAscendantUserSettings::SetTimingAssistEnabled(bool bInEnabled)
{
	bTimingAssist = bInEnabled;
}

bool UAscendantUserSettings::IsAutoStrikeEnabled() const
{
	return bAutoStrike;
}

void UAscendantUserSettings::SetAutoStrikeEnabled(bool bInEnabled)
{
	bAutoStrike = bInEnabled;
}

FBattleSettings UAscendantUserSettings::MakeBattleSettings(int32 InSeed) const
{
	return MakeBattleSettingsFrom(InputLatencyOffsetMs, bTimingAssist, bAutoStrike, InSeed);
}

FBattleSettings UAscendantUserSettings::MakeBattleSettingsFrom(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike, int32 InSeed)
{
	const float SanitizedMs = SanitizeLatencyOffsetMs(InLatencyOffsetMs);

	FBattleSettings Result;
	Result.Seed = InSeed;
	Result.InputLatencyOffset = FMath::Clamp(
		static_cast<double>(SanitizedMs) / 1000.0,
		-BattleRules::MaxInputLatencyOffset,
		BattleRules::MaxInputLatencyOffset);
	Result.bTimingAssist = bInTimingAssist;
	Result.bAutoStrike = bInAutoStrike;
	return Result;
}

float UAscendantUserSettings::SanitizeLatencyOffsetMs(float InMilliseconds)
{
	if (!FMath::IsFinite(InMilliseconds))
	{
		return 0.0f;
	}
	const float Clamped = FMath::Clamp(InMilliseconds, -MaxLatencyOffsetMs, MaxLatencyOffsetMs);
	const float Rounded = FMath::RoundToFloat(Clamped);
	return Rounded == 0.0f ? 0.0f : Rounded;
}
