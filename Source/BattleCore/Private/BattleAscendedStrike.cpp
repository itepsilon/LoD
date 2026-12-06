#include "BattleAscendedStrike.h"

FAscendedStrikeRun::FAscendedStrikeRun(const FAscendedStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike)
	: Definition(InDefinition)
	, Timing(InTiming)
	, bAutoStrike(bInAutoStrike)
{
	bFinished = Definition.Zones.IsEmpty()
		|| Definition.MaxPresses <= 0
		|| Definition.SweepPeriod <= 0.0
		|| !FMath::IsFinite(Definition.SweepPeriod);
}

double FAscendedStrikeRun::NeedlePosition(double DisplayTime) const
{
	if (Definition.SweepPeriod <= 0.0 || !FMath::IsFinite(Definition.SweepPeriod))
	{
		return 0.0;
	}
	const double Turns = DisplayTime / Definition.SweepPeriod;
	return Turns - FMath::FloorToDouble(Turns);
}

double FAscendedStrikeRun::ZoneScale() const
{
	return Timing.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
}

int32 FAscendedStrikeRun::FindMatchingZone(double Position) const
{
	const double Scale = ZoneScale();
	for (int32 ZoneIndex = 0; ZoneIndex < Definition.Zones.Num(); ++ZoneIndex)
	{
		const FDialZone& Zone = Definition.Zones[ZoneIndex];
		const double Start = static_cast<double>(Zone.Start);
		const double End = static_cast<double>(Zone.End);
		const double Center = 0.5 * (Start + End);
		const double HalfWidth = 0.5 * (End - Start) * Scale;
		double Delta = FMath::Abs(Position - Center);
		Delta -= FMath::FloorToDouble(Delta);
		Delta = FMath::Min(Delta, 1.0 - Delta);
		if (Delta <= HalfWidth + BattleRules::JudgeEpsilon)
		{
			return ZoneIndex;
		}
	}
	return INDEX_NONE;
}

bool FAscendedStrikeRun::IsInZone(double Position) const
{
	return FindMatchingZone(Position) != INDEX_NONE;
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
	const bool bBeforeStart = Adjusted < -BattleRules::JudgeEpsilon;
	const bool bTimedOut = IsTimedOut(Adjusted);
	bool bHit = false;
	if (!bBeforeStart && !bTimedOut)
	{
		const int32 ZoneIndex = FindMatchingZone(NeedlePosition(Adjusted));
		if (ZoneIndex != INDEX_NONE)
		{
			const FDialZone& Zone = Definition.Zones[ZoneIndex];
			const double Center = 0.5 * (static_cast<double>(Zone.Start) + static_cast<double>(Zone.End));
			const int32 PassIndex = FMath::FloorToInt((Adjusted / Definition.SweepPeriod) - Center + 0.5);
			if (ZoneIndex != LastHitZoneIndex || PassIndex != LastHitPassIndex)
			{
				bHit = true;
				LastHitZoneIndex = ZoneIndex;
				LastHitPassIndex = PassIndex;
			}
		}
	}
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
