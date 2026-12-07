#include "Settings/AscendantUserSettings.h"
#include "Engine/Engine.h"

UAscendantUserSettings* UAscendantUserSettings::Get()
{
	return GEngine ? Cast<UAscendantUserSettings>(GEngine->GetGameUserSettings()) : nullptr;
}

void UAscendantUserSettings::SetToDefaults()
{
	Super::SetToDefaults();
	InputLatencyOffsetMs = 0.0f;
	bTimingAssist = false;
	bAutoStrike = false;
	MusicVolumePercent = DefaultMusicVolumePercent;
	SfxVolumePercent = DefaultSfxVolumePercent;
	bAudioBeatGuide = true;
	AscendCinematicMode = EAscendCinematicMode::Full;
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

int32 UAscendantUserSettings::GetMusicVolumePercent() const
{
	return SanitizeVolumePercent(MusicVolumePercent);
}

void UAscendantUserSettings::SetMusicVolumePercent(int32 InPercent)
{
	MusicVolumePercent = SanitizeVolumePercent(InPercent);
}

float UAscendantUserSettings::GetMusicVolumeNormalized() const
{
	return static_cast<float>(GetMusicVolumePercent()) / 100.0f;
}

int32 UAscendantUserSettings::GetSfxVolumePercent() const
{
	return SanitizeVolumePercent(SfxVolumePercent);
}

void UAscendantUserSettings::SetSfxVolumePercent(int32 InPercent)
{
	SfxVolumePercent = SanitizeVolumePercent(InPercent);
}

float UAscendantUserSettings::GetSfxVolumeNormalized() const
{
	return static_cast<float>(GetSfxVolumePercent()) / 100.0f;
}

bool UAscendantUserSettings::IsAudioBeatGuideEnabled() const
{
	return bAudioBeatGuide;
}

void UAscendantUserSettings::SetAudioBeatGuideEnabled(bool bInEnabled)
{
	bAudioBeatGuide = bInEnabled;
}

EAscendCinematicMode UAscendantUserSettings::GetAscendCinematicMode() const
{
	return SanitizeAscendCinematicMode(AscendCinematicMode);
}

void UAscendantUserSettings::SetAscendCinematicMode(EAscendCinematicMode InMode)
{
	AscendCinematicMode = SanitizeAscendCinematicMode(InMode);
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

int32 UAscendantUserSettings::SanitizeVolumePercent(int32 InPercent)
{
	return FMath::Clamp(InPercent, 0, 100);
}

EAscendCinematicMode UAscendantUserSettings::SanitizeAscendCinematicMode(EAscendCinematicMode InMode)
{
	return (static_cast<uint8>(InMode) <= static_cast<uint8>(EAscendCinematicMode::Off))
		? InMode
		: EAscendCinematicMode::Full;
}
