#include "Battle/BattleFlow.h"

FBattleFlow::FBattleFlow(const FBattleEventPacing& InPacing)
	: Playback(InPacing)
{
}

void FBattleFlow::SetPacing(const FBattleEventPacing& InPacing)
{
	Playback.SetPacing(InPacing);
}

ECommandResult FBattleFlow::Begin(const FBattleSetup& InSetup, TArray<FString>* OutErrors)
{
	Playback.Reset();
	StrikeClock.Stop();
	Simulation = FBattleSimulation();

	const ECommandResult Result = Simulation.Start(InSetup, OutErrors);
	if (Result != ECommandResult::Ok)
	{
		SetState(EBattleFlowState::Idle);
		return Result;
	}

	Playback.Enqueue(Simulation.ConsumeEvents());
	SetState(EBattleFlowState::Presenting);
	return ECommandResult::Ok;
}

void FBattleFlow::Tick(double DeltaSeconds, double NowSeconds)
{
	if (State == EBattleFlowState::Presenting)
	{
		bool bEnteredStriking = false;
		TArray<FBattleEvent> DrainedLiveEvents;

		Playback.Tick(DeltaSeconds, [this, NowSeconds, &bEnteredStriking, &DrainedLiveEvents](const FBattleEvent& Event)
		{
			OnEvent.Broadcast(Event, false);
			if (Event.Type == EBattleEventType::ChainStrikeBegan || Event.Type == EBattleEventType::AscendedStrikeBegan)
			{
				StrikeClock.Start(NowSeconds);
				DrainedLiveEvents = Playback.DrainQueued();
				bEnteredStriking = true;
			}
		});

		if (bEnteredStriking)
		{
			for (const FBattleEvent& LiveEvent : DrainedLiveEvents)
			{
				OnEvent.Broadcast(LiveEvent, true);
			}
			SetState(EBattleFlowState::Striking);
			return;
		}

		if (Playback.IsIdle())
		{
			if (Simulation.IsOver())
			{
				SetState(EBattleFlowState::Finished);
			}
			else if (Simulation.GetPhase() == EBattlePhase::AwaitingCommand)
			{
				SetState(EBattleFlowState::AwaitingCommand);
			}
		}
		return;
	}

	if (State == EBattleFlowState::Striking)
	{
		const double Elapsed = StrikeClock.ElapsedAt(NowSeconds);
		Simulation.AdvanceTime(Elapsed);
		ProcessStrikeEvents(Simulation.ConsumeEvents());
	}
}

ECommandResult FBattleFlow::SubmitCommand(EBattleCommand Command, int32 TargetIndex)
{
	if (State != EBattleFlowState::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	ECommandResult Result = ECommandResult::InvalidSetup;
	switch (Command)
	{
	case EBattleCommand::Attack:
		Result = Simulation.Attack(TargetIndex);
		break;
	case EBattleCommand::Defend:
		Result = Simulation.Defend();
		break;
	case EBattleCommand::Item:
		Result = ECommandResult::InvalidItem;
		break;
	case EBattleCommand::Ascend:
		Result = Simulation.Ascend();
		break;
	case EBattleCommand::Magic:
		Result = ECommandResult::InvalidSpell;
		break;
	}

	if (Result != ECommandResult::Ok)
	{
		return Result;
	}

	Playback.Enqueue(Simulation.ConsumeEvents());
	SetState(EBattleFlowState::Presenting);
	return ECommandResult::Ok;
}

ECommandResult FBattleFlow::SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex)
{
	if (State != EBattleFlowState::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	const ECommandResult Result = Simulation.UseItem(InSlotIndex, InTargetIndex);
	if (Result != ECommandResult::Ok)
	{
		return Result;
	}

	Playback.Enqueue(Simulation.ConsumeEvents());
	SetState(EBattleFlowState::Presenting);
	return ECommandResult::Ok;
}

ECommandResult FBattleFlow::SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex)
{
	if (State != EBattleFlowState::AwaitingCommand)
	{
		return ECommandResult::WrongPhase;
	}

	const ECommandResult Result = Simulation.CastSpell(InSpellIndex, InTargetIndex);
	if (Result != ECommandResult::Ok)
	{
		return Result;
	}

	Playback.Enqueue(Simulation.ConsumeEvents());
	SetState(EBattleFlowState::Presenting);
	return ECommandResult::Ok;
}

void FBattleFlow::StrikePressed(double PressSeconds)
{
	if (State != EBattleFlowState::Striking)
	{
		return;
	}

	const double Elapsed = StrikeClock.ElapsedAt(PressSeconds);
	Simulation.StrikePress(Elapsed);
	ProcessStrikeEvents(Simulation.ConsumeEvents());
}

ECommandResult FBattleFlow::UpdateAccessibility(double InputLatencyOffset, bool bTimingAssist, bool bAutoStrike)
{
	return Simulation.UpdateAccessibility(InputLatencyOffset, bTimingAssist, bAutoStrike);
}

int32 FBattleFlow::AcquireHold()
{
	return Playback.AcquireHold();
}

void FBattleFlow::ReleaseHold(int32 HoldId)
{
	Playback.ReleaseHold(HoldId);
}

void FBattleFlow::SkipCurrentEventDuration(EBattleEventType ExpectedType)
{
	if (State == EBattleFlowState::Presenting)
	{
		Playback.SkipCurrentMinDuration(ExpectedType);
	}
}

EBattleFlowState FBattleFlow::GetState() const
{
	return State;
}

const FBattleSimulation& FBattleFlow::GetSimulation() const
{
	return Simulation;
}

double FBattleFlow::GetStrikeElapsed(double NowSeconds) const
{
	if (State != EBattleFlowState::Striking)
	{
		return 0.0;
	}
	return StrikeClock.ElapsedAt(NowSeconds);
}

int32 FBattleFlow::GetPlaybackTimeoutCount() const
{
	return Playback.GetTimeoutCount();
}

void FBattleFlow::SetState(EBattleFlowState NewState)
{
	if (State == NewState)
	{
		return;
	}
	State = NewState;
	OnStateChanged.Broadcast(State);
}

void FBattleFlow::ProcessStrikeEvents(TArray<FBattleEvent>&& Events)
{
	int32 StrikeEndIndex = INDEX_NONE;
	for (int32 Index = 0; Index < Events.Num(); ++Index)
	{
		const EBattleEventType Type = Events[Index].Type;
		if (Type == EBattleEventType::ChainStrikeEnded || Type == EBattleEventType::AscendedStrikeEnded)
		{
			StrikeEndIndex = Index;
			break;
		}
	}

	const int32 LiveCount = (StrikeEndIndex == INDEX_NONE) ? Events.Num() : StrikeEndIndex;
	for (int32 Index = 0; Index < LiveCount; ++Index)
	{
		OnEvent.Broadcast(Events[Index], true);
	}

	if (StrikeEndIndex != INDEX_NONE)
	{
		TArray<FBattleEvent> PacedEvents;
		PacedEvents.Reserve(Events.Num() - StrikeEndIndex);
		for (int32 Index = StrikeEndIndex; Index < Events.Num(); ++Index)
		{
			PacedEvents.Add(Events[Index]);
		}
		StrikeClock.Stop();
		Playback.Enqueue(PacedEvents);
		SetState(EBattleFlowState::Presenting);
	}
}
