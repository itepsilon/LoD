#include "BattleAscendedStrike.h"

FAscendedStrikeRun::FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike)
	: Definition(InDefinition)
	, Timing(InTiming)
	, bAutoStrike(bInAutoStrike)
{
	bFinished = Definition.Zones.IsEmpty() || Definition.MaxPresses <= 0;
}

double FAscendedStrikeRun::NeedlePosition(double DisplayTime) const
{
	const double Turns = DisplayTime / Definition.SweepPeriod;
	return Turns - FMath::FloorToDouble(Turns);
}

bool FAscendedStrikeRun::IsInZone(double Position) const
{
	const double Scale = Timing.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
	for (const FDialZone& Zone : Definition.Zones)
	{
		const double Start = static_cast<double>(Zone.Start);
		const double End = static_cast<double>(Zone.End);
		const double Center = 0.5 * (Start + End);
		const double HalfWidth = 0.5 * (End - Start) * Scale;
		double Delta = FMath::Abs(Position - Center);
		Delta -= FMath::FloorToDouble(Delta);
		Delta = FMath::Min(Delta, 1.0 - Delta);
		if (Delta <= HalfWidth + BattleRules::JudgeEpsilon)
		{
			return true;
		}
	}
	return false;
}

bool FAscendedStrikeRun::IsTimedOut(double AdjustedTime) const
{
	return (AdjustedTime - LastHitTime) > Definition.SweepPeriod + BattleRules::JudgeEpsilon;
}

TOptional<FDialJudgement> FAscendedStrikeRun::Press(double Time)
{
	if (bFinished || bAutoStrike)
	{
		return TOptional<FDialJudgement>();
	}
	const double Adjusted = Time - Timing.InputLatencyOffset;
	const bool bTimedOut = IsTimedOut(Adjusted);
	const bool bHit = !bTimedOut && IsInZone(NeedlePosition(Adjusted));
	return TOptional<FDialJudgement>(Register(bHit, Adjusted));
}

TArray<FDialJudgement> FAscendedStrikeRun::Tick(double Time)
{
	TArray<FDialJudgement> Judgements;
	if (bAutoStrike)
	{
		while (!bFinished)
		{
			const double Next = NextZoneCenterTime(LastHitTime);
			if (Time < Next)
			{
				break;
			}
			Judgements.Add(Register(true, Next));
		}
		return Judgements;
	}

	const double Adjusted = Time - Timing.InputLatencyOffset;
	if (!bFinished && IsTimedOut(Adjusted))
	{
		Judgements.Add(Register(false, Adjusted));
	}
	return Judgements;
}

FDialJudgement FAscendedStrikeRun::Register(bool bHit, double Time)
{
	FDialJudgement Judgement;
	Judgement.PressIndex = Presses;
	Judgement.bHit = bHit;
	++Presses;

	if (bHit)
	{
		++Hits;
		LastHitTime = Time;
		bFinished = Hits >= Definition.MaxPresses;
	}
	else
	{
		bFinished = true;
	}
	return Judgement;
}

double FAscendedStrikeRun::NextZoneCenterTime(double After) const
{
	const double Period = Definition.SweepPeriod;
	const double SweepStart = FMath::FloorToDouble(After / Period) * Period;
	double Best = TNumericLimits<double>::Max();
	for (int32 Sweep = 0; Sweep < 2; ++Sweep)
	{
		for (const FDialZone& Zone : Definition.Zones)
		{
			const double Center = 0.5 * (static_cast<double>(Zone.Start) + static_cast<double>(Zone.End));
			const double Candidate = SweepStart + static_cast<double>(Sweep) * Period + Center * Period;
			if (Candidate > After + BattleRules::JudgeEpsilon && Candidate < Best)
			{
				Best = Candidate;
			}
		}
	}
	return Best;
}
