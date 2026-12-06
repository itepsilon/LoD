#include "Input/LatencyCalibration.h"
#include "BattleTypes.h"

void FLatencyCalibration::Reset()
{
	for (int32 PulseIndex = 0; PulseIndex < NumPulses; ++PulseIndex)
	{
		bPulseUsed[PulseIndex] = false;
	}
	Errors.Reset();
}

double FLatencyCalibration::PulseTime(int32 Index) const
{
	return FirstPulseTime + static_cast<double>(Index) * PulseInterval;
}

double FLatencyCalibration::TotalDuration() const
{
	return PulseTime(NumPulses - 1) + PulseInterval;
}

void FLatencyCalibration::RecordPress(double Time)
{
	if (!FMath::IsFinite(Time))
	{
		return;
	}

	int32 BestPulse = INDEX_NONE;
	double BestAbsError = TNumericLimits<double>::Max();
	double BestSignedError = 0.0;

	for (int32 PulseIndex = 0; PulseIndex < NumPulses; ++PulseIndex)
	{
		if (bPulseUsed[PulseIndex])
		{
			continue;
		}
		const double SignedError = Time - PulseTime(PulseIndex);
		const double AbsError = FMath::Abs(SignedError);
		if (AbsError < BestAbsError)
		{
			BestAbsError = AbsError;
			BestSignedError = SignedError;
			BestPulse = PulseIndex;
		}
	}

	if (BestPulse == INDEX_NONE || BestAbsError > MaxAcceptedError + BattleRules::JudgeEpsilon)
	{
		return;
	}

	bPulseUsed[BestPulse] = true;
	Errors.Add(BestSignedError);
}

int32 FLatencyCalibration::NumSamples() const
{
	return Errors.Num();
}

bool FLatencyCalibration::HasResult() const
{
	return Errors.Num() >= MinSamples;
}

double FLatencyCalibration::SuggestedOffsetSeconds() const
{
	if (!HasResult())
	{
		return 0.0;
	}

	int32 DiscardIndex = INDEX_NONE;
	if (Errors.Num() >= 5)
	{
		double LargestAbsError = -1.0;
		for (int32 Index = 0; Index < Errors.Num(); ++Index)
		{
			const double AbsError = FMath::Abs(Errors[Index]);
			if (AbsError > LargestAbsError)
			{
				LargestAbsError = AbsError;
				DiscardIndex = Index;
			}
		}
	}

	double Sum = 0.0;
	int32 Count = 0;
	for (int32 Index = 0; Index < Errors.Num(); ++Index)
	{
		if (Index == DiscardIndex)
		{
			continue;
		}
		Sum += Errors[Index];
		++Count;
	}

	if (Count <= 0)
	{
		return 0.0;
	}

	const double Mean = Sum / static_cast<double>(Count);
	const double Clamped = FMath::Clamp(Mean, -BattleRules::MaxInputLatencyOffset, BattleRules::MaxInputLatencyOffset);
	const double Rounded = FMath::RoundToDouble(Clamped * 1000.0) / 1000.0;
	return Rounded == 0.0 ? 0.0 : Rounded;
}
