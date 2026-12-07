#include "Settings/AscendantUserSettings.h"
#include "Engine/Engine.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "AscendantGameTestFlags.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FAscendantUserSettingsSpec, "Ascendant.Game.Settings.User", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FAscendantUserSettingsSpec)

void FAscendantUserSettingsSpec::Define()
{
	It(TEXT("constructs with clean defaults and registers as GEngine GameUserSettings"), [this]()
	{
		const UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());
		TestNotNull(TEXT("transient settings created"), Settings);
		TestEqual(TEXT("default latency 0 ms"), Settings->GetInputLatencyOffsetMs(), 0.0f);
		TestFalse(TEXT("default Timing Assist off"), Settings->IsTimingAssistEnabled());
		TestFalse(TEXT("default Auto-Strike off"), Settings->IsAutoStrikeEnabled());
		TestEqual(TEXT("default MusicVolumePercent 70"), Settings->GetMusicVolumePercent(), 70);
		TestEqual(TEXT("default SfxVolumePercent 85"), Settings->GetSfxVolumePercent(), 85);
		TestTrue(TEXT("default AudioBeatGuide on"), Settings->IsAudioBeatGuideEnabled());
		TestEqual(TEXT("default AscendCinematicMode Full"), Settings->GetAscendCinematicMode(), EAscendCinematicMode::Full);
		TestNearlyEqual(TEXT("default normalized music 0x70"), Settings->GetMusicVolumeNormalized(), 0.70f, 1e-4f);
		TestNearlyEqual(TEXT("default normalized sfx 0x85"), Settings->GetSfxVolumeNormalized(), 0.85f, 1e-4f);

		if (GEngine && GEngine->GetGameUserSettings())
		{
			TestNotNull(TEXT("GEngine uses UAscendantUserSettings"), UAscendantUserSettings::Get());
		}
	});

	It(TEXT("clamps latency offset to plus or minus 100 ms rounds to whole ms and guards non-finite values"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());

		Settings->SetInputLatencyOffsetMs(34.6f);
		TestEqual(TEXT("rounded up to 35 ms"), Settings->GetInputLatencyOffsetMs(), 35.0f);

		Settings->SetInputLatencyOffsetMs(-22.4f);
		TestEqual(TEXT("rounded to -22 ms"), Settings->GetInputLatencyOffsetMs(), -22.0f);

		Settings->SetInputLatencyOffsetMs(250.0f);
		TestEqual(TEXT("clamped to +100 ms"), Settings->GetInputLatencyOffsetMs(), 100.0f);

		Settings->SetInputLatencyOffsetMs(-140.0f);
		TestEqual(TEXT("clamped to -100 ms"), Settings->GetInputLatencyOffsetMs(), -100.0f);

		Settings->SetInputLatencyOffsetMs(std::numeric_limits<float>::quiet_NaN());
		TestEqual(TEXT("NaN sanitized to 0 ms"), Settings->GetInputLatencyOffsetMs(), 0.0f);
	});

	It(TEXT("clamps music and sfx volume percents to 0 through 100 and resets all fields in SetToDefaults"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());

		Settings->SetMusicVolumePercent(135);
		TestEqual(TEXT("music clamped at 100"), Settings->GetMusicVolumePercent(), 100);
		TestNearlyEqual(TEXT("music normalized 1"), Settings->GetMusicVolumeNormalized(), 1.0f, 1e-4f);

		Settings->SetMusicVolumePercent(-15);
		TestEqual(TEXT("music clamped at 0"), Settings->GetMusicVolumePercent(), 0);
		TestNearlyEqual(TEXT("music normalized 0"), Settings->GetMusicVolumeNormalized(), 0.0f, 1e-4f);

		Settings->SetSfxVolumePercent(140);
		TestEqual(TEXT("sfx clamped at 100"), Settings->GetSfxVolumePercent(), 100);

		Settings->SetSfxVolumePercent(-5);
		TestEqual(TEXT("sfx clamped at 0"), Settings->GetSfxVolumePercent(), 0);

		Settings->SetAudioBeatGuideEnabled(false);
		TestFalse(TEXT("AudioBeatGuide toggled off"), Settings->IsAudioBeatGuideEnabled());

		Settings->SetAscendCinematicMode(static_cast<EAscendCinematicMode>(99));
		TestEqual(TEXT("Invalid AscendCinematicMode sanitized to Full"), Settings->GetAscendCinematicMode(), EAscendCinematicMode::Full);

		Settings->SetAscendCinematicMode(EAscendCinematicMode::Short);
		TestEqual(TEXT("AscendCinematicMode set to Short"), Settings->GetAscendCinematicMode(), EAscendCinematicMode::Short);

		Settings->SetInputLatencyOffsetMs(40.0f);
		Settings->SetTimingAssistEnabled(true);
		Settings->SetAutoStrikeEnabled(true);

		Settings->SetToDefaults();
		TestEqual(TEXT("reset latency 0"), Settings->GetInputLatencyOffsetMs(), 0.0f);
		TestFalse(TEXT("reset TimingAssist false"), Settings->IsTimingAssistEnabled());
		TestFalse(TEXT("reset AutoStrike false"), Settings->IsAutoStrikeEnabled());
		TestEqual(TEXT("reset MusicVolumePercent 70"), Settings->GetMusicVolumePercent(), 70);
		TestEqual(TEXT("reset SfxVolumePercent 85"), Settings->GetSfxVolumePercent(), 85);
		TestTrue(TEXT("reset AudioBeatGuide true"), Settings->IsAudioBeatGuideEnabled());
		TestEqual(TEXT("reset AscendCinematicMode Full"), Settings->GetAscendCinematicMode(), EAscendCinematicMode::Full);
	});

	It(TEXT("converts milliseconds to seconds and propagates flags and seed in MakeBattleSettings"), [this]()
	{
		UAscendantUserSettings* Settings = NewObject<UAscendantUserSettings>(GetTransientPackage());
		Settings->SetInputLatencyOffsetMs(45.0f);
		Settings->SetTimingAssistEnabled(true);
		Settings->SetAutoStrikeEnabled(true);

		const FBattleSettings Built = Settings->MakeBattleSettings(12345);
		TestEqual(TEXT("seed"), Built.Seed, 12345);
		TestNearlyEqual(TEXT("45 ms converted to seconds"), Built.InputLatencyOffset, 0.045, 1e-9);
		TestTrue(TEXT("timing assist"), Built.bTimingAssist);
		TestTrue(TEXT("auto strike"), Built.bAutoStrike);

		const FBattleSettings ClampedStatic = UAscendantUserSettings::MakeBattleSettingsFrom(-175.4f, false, true, 99);
		TestEqual(TEXT("static seed"), ClampedStatic.Seed, 99);
		TestNearlyEqual(TEXT("static clamped to -100 ms in seconds"), ClampedStatic.InputLatencyOffset, -0.100, 1e-9);
		TestFalse(TEXT("static timing assist"), ClampedStatic.bTimingAssist);
		TestTrue(TEXT("static auto strike"), ClampedStatic.bAutoStrike);
	});
}

#endif
