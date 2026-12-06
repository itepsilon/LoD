#include "Battle/BattleStrikeClock.h"
#include "Input/LatencyCalibration.h"
#include "Misc/AutomationTest.h"
#include "AscendantGameTestFlags.h"
#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

BEGIN_DEFINE_SPEC(FBattleStrikeClockSpec, "Ascendant.Game.Timing.StrikeClock", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FBattleStrikeClockSpec)

void FBattleStrikeClockSpec::Define()
{
	It(TEXT("returns zero when not running and after Stop"), [this]()
	{
		FBattleStrikeClock Clock;
		TestFalse(TEXT("initially stopped"), Clock.IsRunning());
		TestEqual(TEXT("elapsed while stopped"), Clock.ElapsedAt(25.0), 0.0);

		Clock.Start(10.0);
		TestTrue(TEXT("running after Start"), Clock.IsRunning());

		Clock.Stop();
		TestFalse(TEXT("stopped after Stop"), Clock.IsRunning());
		TestEqual(TEXT("elapsed zero after Stop"), Clock.ElapsedAt(15.0), 0.0);
	});

	It(TEXT("measures elapsed seconds since Start and never returns negative"), [this]()
	{
		FBattleStrikeClock Clock;
		Clock.Start(100.0);
		TestNearlyEqual(TEXT("at start"), Clock.ElapsedAt(100.0), 0.0, 1e-9);
		TestNearlyEqual(TEXT("800 ms later"), Clock.ElapsedAt(100.8), 0.8, 1e-9);
		TestEqual(TEXT("timestamp before start clamped to zero"), Clock.ElapsedAt(99.5), 0.0);
	});
}

BEGIN_DEFINE_SPEC(FLatencyCalibrationSpec, "Ascendant.Game.Timing.Calibration", ASCENDANT_GAME_TEST_FLAGS)
END_DEFINE_SPEC(FLatencyCalibrationSpec)

void FLatencyCalibrationSpec::Define()
{
	It(TEXT("computes pulse schedule and total duration"), [this]()
	{
		const FLatencyCalibration Calibration;
		TestNearlyEqual(TEXT("first pulse"), Calibration.PulseTime(0), 1.5, 1e-9);
		TestNearlyEqual(TEXT("second pulse"), Calibration.PulseTime(1), 2.25, 1e-9);
		TestNearlyEqual(TEXT("last pulse"), Calibration.PulseTime(7), 6.75, 1e-9);
		TestNearlyEqual(TEXT("total duration"), Calibration.TotalDuration(), 7.5, 1e-9);
	});

	It(TEXT("suggests zero offset for exact presses"), [this]()
	{
		FLatencyCalibration Calibration;
		for (int32 Index = 0; Index < FLatencyCalibration::NumPulses; ++Index)
		{
			Calibration.RecordPress(Calibration.PulseTime(Index));
		}
		TestTrue(TEXT("has result"), Calibration.HasResult());
		TestEqual(TEXT("8 samples"), Calibration.NumSamples(), 8);
		TestNearlyEqual(TEXT("zero offset"), Calibration.SuggestedOffsetSeconds(), 0.0, 1e-9);
	});

	It(TEXT("suggests 40 ms when presses are consistently 40 ms late and rounds to whole ms"), [this]()
	{
		FLatencyCalibration Calibration;
		for (int32 Index = 0; Index < 6; ++Index)
		{
			Calibration.RecordPress(Calibration.PulseTime(Index) + 0.0404);
		}
		TestTrue(TEXT("has result"), Calibration.HasResult());
		TestNearlyEqual(TEXT("rounded to 40 ms"), Calibration.SuggestedOffsetSeconds(), 0.040, 1e-9);
	});

	It(TEXT("clamps large late and early offsets to plus or minus 100 ms"), [this]()
	{
		FLatencyCalibration Late;
		FLatencyCalibration Early;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			Late.RecordPress(Late.PulseTime(Index) + 0.180);
			Early.RecordPress(Early.PulseTime(Index) - 0.180);
		}
		TestNearlyEqual(TEXT("late clamped to +100 ms"), Late.SuggestedOffsetSeconds(), 0.100, 1e-9);
		TestNearlyEqual(TEXT("early clamped to -100 ms"), Early.SuggestedOffsetSeconds(), -0.100, 1e-9);
	});

	It(TEXT("discards the single largest absolute error when five or more samples exist"), [this]()
	{
		FLatencyCalibration FiveSamples;
		for (int32 Index = 0; Index < 4; ++Index)
		{
			FiveSamples.RecordPress(FiveSamples.PulseTime(Index) + 0.030);
		}
		// 5th sample is a wild early press (-220 ms) still inside MaxAcceptedError (250 ms).
		FiveSamples.RecordPress(FiveSamples.PulseTime(4) - 0.220);
		TestEqual(TEXT("5 samples recorded"), FiveSamples.NumSamples(), 5);
		TestNearlyEqual(TEXT("outlier discarded leaving 30 ms"), FiveSamples.SuggestedOffsetSeconds(), 0.030, 1e-9);

		// With exactly 4 samples, no outlier is discarded: (30 + 30 + 30 + 70) / 4 = 40 ms.
		FLatencyCalibration FourSamples;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			FourSamples.RecordPress(FourSamples.PulseTime(Index) + 0.030);
		}
		FourSamples.RecordPress(FourSamples.PulseTime(3) + 0.070);
		TestNearlyEqual(TEXT("4 samples keep all values"), FourSamples.SuggestedOffsetSeconds(), 0.040, 1e-9);
	});

	It(TEXT("ignores far or non-finite presses and pairs at most one press per pulse"), [this]()
	{
		FLatencyCalibration Calibration;
		Calibration.RecordPress(0.2); // far before first pulse
		Calibration.RecordPress(Calibration.PulseTime(0) + 0.30); // outside 250 ms window
		Calibration.RecordPress( std::numeric_limits<double>::quiet_NaN() );
		TestEqual(TEXT("far and NaN presses ignored"), Calibration.NumSamples(), 0);

		Calibration.RecordPress(Calibration.PulseTime(0) + 0.020);
		Calibration.RecordPress(Calibration.PulseTime(0) + 0.050); // duplicate press on pulse 0
		TestEqual(TEXT("only one press accepted for pulse 0"), Calibration.NumSamples(), 1);
	});

	It(TEXT("reports no result below four samples and clears on Reset"), [this]()
	{
		FLatencyCalibration Calibration;
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Calibration.RecordPress(Calibration.PulseTime(Index) + 0.050);
		}
		TestFalse(TEXT("no result with 3 samples"), Calibration.HasResult());
		TestEqual(TEXT("zero offset when no result"), Calibration.SuggestedOffsetSeconds(), 0.0);

		Calibration.RecordPress(Calibration.PulseTime(3) + 0.050);
		TestTrue(TEXT("has result at 4 samples"), Calibration.HasResult());

		Calibration.Reset();
		TestEqual(TEXT("samples cleared"), Calibration.NumSamples(), 0);
		TestFalse(TEXT("no result after Reset"), Calibration.HasResult());
	});
}

#endif
