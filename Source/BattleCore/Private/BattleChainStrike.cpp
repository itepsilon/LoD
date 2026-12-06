#include "BattleChainStrike.h"

FChainStrikeRun::FChainStrikeRun(const FChainStrikeDefinition& InDefinition, const FTimingSettings& InTiming, bool bInAutoStrike, int32 InCounterBeatIndex)
	: Definition(InDefinition)
	, Timing(InTiming)
	, bAutoStrike(bInAutoStrike)
	, CounterBeatIndex(InCounterBeatIndex)
{
	bFinished = Definition.Beats.IsEmpty();
}

TOptional<FBeatJudgement> FChainStrikeRun::Press(double Time)
{
	if (bFinished || bAutoStrike)
	{
		return TOptional<FBeatJudgement>();
	}
	const EBeatResult Result = FBattleBeatJudge::Judge(Definition.Beats[CurrentBeat], Time, Timing);
	return TOptional<FBeatJudgement>(JudgeCurrent(Result));
}

TArray<FBeatJudgement> FChainStrikeRun::Tick(double Time)
{
	TArray<FBeatJudgement> Judgements;
	while (!bFinished)
	{
		const FBeatDefinition& Beat = Definition.Beats[CurrentBeat];
		if (bAutoStrike)
		{
			if (Time < Beat.TargetTime)
			{
				break;
			}
			Judgements.Add(JudgeCurrent(EBeatResult::Good));
		}
		else
		{
			if (Time <= FBattleBeatJudge::WindowEnd(Beat, Timing) + BattleRules::JudgeEpsilon)
			{
				break;
			}
			Judgements.Add(JudgeCurrent(EBeatResult::Miss));
		}
	}
	return Judgements;
}

FBeatJudgement FChainStrikeRun::JudgeCurrent(EBeatResult Result)
{
	FBeatJudgement Judgement;
	Judgement.BeatIndex = CurrentBeat;
	Judgement.Result = Result;
	Judgement.bCounterBeat = (CurrentBeat == CounterBeatIndex);

	if (Result == EBeatResult::Miss)
	{
		bFinished = true;
	}
	else
	{
		++Landed;
		++CurrentBeat;
		bFinished = CurrentBeat >= Definition.Beats.Num();
	}
	return Judgement;
}
