#pragma once

#include "CoreMinimal.h"

class ASCENDANTGAME_API FLatencyCalibration
{
public:
	static constexpr int32 NumPulses = 8;
	static constexpr double FirstPulseTime = 1.5;
	static constexpr double PulseInterval = 0.75;
	static constexpr double MaxAcceptedError = 0.25;
	static constexpr int32 MinSamples = 4;

	void Reset();
	double PulseTime(int32 Index) const;      // FirstPulseTime + Index * PulseInterval
	double TotalDuration() const;             // PulseTime(NumPulses - 1) + PulseInterval
	/** Pairs the press with the nearest pulse not yet pressed if within MaxAcceptedError; otherwise ignored. */
	void RecordPress(double Time);
	int32 NumSamples() const;
	bool HasResult() const;                   // NumSamples() >= MinSamples
	/** Mean (press - pulse); with >= 5 samples the single largest |error| is discarded first. Clamped to +/-BattleRules::MaxInputLatencyOffset, rounded to whole milliseconds. 0 when !HasResult(). */
	double SuggestedOffsetSeconds() const;

private:
	bool bPulseUsed[NumPulses] = {};
	TArray<double> Errors;
};
