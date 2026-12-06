#include "BattleBeatJudge.h"

double FBattleBeatJudge::WindowMultiplier(const FTimingSettings& Timing)
{
	return Timing.bTimingAssist ? BattleRules::TimingAssistWindowMultiplier : 1.0;
}

EBeatResult FBattleBeatJudge::Judge(const FBeatDefinition& Beat, double PressTime, const FTimingSettings& Timing)
{
	const double Delta = FMath::Abs((PressTime - Timing.InputLatencyOffset) - Beat.TargetTime);
	const double Scale = WindowMultiplier(Timing);
	if (Delta <= Beat.PerfectWindow * Scale + BattleRules::JudgeEpsilon)
	{
		return EBeatResult::Perfect;
	}
	if (Delta <= Beat.GoodWindow * Scale + BattleRules::JudgeEpsilon)
	{
		return EBeatResult::Good;
	}
	return EBeatResult::Miss;
}

double FBattleBeatJudge::WindowEnd(const FBeatDefinition& Beat, const FTimingSettings& Timing)
{
	return Beat.TargetTime + Beat.GoodWindow * WindowMultiplier(Timing) + Timing.InputLatencyOffset;
}
