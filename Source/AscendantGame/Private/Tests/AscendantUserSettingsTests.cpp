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
