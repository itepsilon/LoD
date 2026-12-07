#include "Battle/BattleEventPlayback.h"
#include "AscendantLog.h"

namespace
{
	constexpr double PlaybackDurationEpsilon = 1e-7;
}

FBattleEventPlayback::FBattleEventPlayback(const FBattleEventPacing& InPacing)
	: Pacing(InPacing)
{
}

void FBattleEventPlayback::SetPacing(const FBattleEventPacing& InPacing)
{
	Pacing = InPacing;
}

const FBattleEventPacing& FBattleEventPlayback::GetPacing() const
{
	return Pacing;
}

void FBattleEventPlayback::Enqueue(const TArray<FBattleEvent>& Events)
{
	Queue.Append(Events);
}

void FBattleEventPlayback::Tick(double DeltaSeconds, TFunctionRef<void(const FBattleEvent&)> Present)
{
	const double SafeDelta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.0, DeltaSeconds) : 0.0;

	if (CurrentEvent.IsSet())
	{
		CurrentElapsed += SafeDelta;
		const double RequiredDuration = static_cast<double>(Pacing.MinDuration(CurrentEvent->Type));
		const double MaxDuration = FMath::Max(0.0, static_cast<double>(Pacing.SafetyTimeout));

		if (CurrentElapsed + PlaybackDurationEpsilon >= RequiredDuration && ActiveHolds.IsEmpty())
		{
			FinishCurrent();
		}
		else if (CurrentElapsed + PlaybackDurationEpsilon >= MaxDuration)
		{
			++TimeoutCount;
			UE_LOG(LogAscendant, Warning,
				TEXT("BattleEventPlayback safety timeout (%.2f s) forced advance past event type %d with %d active hold(s)"),
				CurrentElapsed, static_cast<int32>(CurrentEvent->Type), ActiveHolds.Num());
			FinishCurrent();
		}
	}

	while (!CurrentEvent.IsSet() && QueueHead < Queue.Num())
	{
		const FBattleEvent EventToPresent = Queue[QueueHead++];
		if (QueueHead >= Queue.Num())
		{
			Queue.Reset();
			QueueHead = 0;
		}

		CurrentEvent.Emplace(EventToPresent);
		CurrentElapsed = 0.0;
		ActiveHolds.Reset();

		Present(EventToPresent);

		if (!CurrentEvent.IsSet())
		{
			break;
		}

		const double RequiredDuration = static_cast<double>(Pacing.MinDuration(CurrentEvent->Type));
		if (RequiredDuration <= 0.0 && ActiveHolds.IsEmpty())
		{
			FinishCurrent();
		}
	}
}

int32 FBattleEventPlayback::AcquireHold()
{
	if (!CurrentEvent.IsSet())
	{
		return INDEX_NONE;
	}
	const int32 HoldId = NextHoldId++;
	ActiveHolds.Add(HoldId);
	return HoldId;
}

void FBattleEventPlayback::ReleaseHold(int32 HoldId)
{
	if (HoldId != INDEX_NONE)
	{
		ActiveHolds.Remove(HoldId);
	}
}

void FBattleEventPlayback::SkipCurrentMinDuration(EBattleEventType ExpectedType)
{
	if (CurrentEvent.IsSet() && CurrentEvent->Type == ExpectedType)
	{
		const double RequiredDuration = static_cast<double>(Pacing.MinDuration(CurrentEvent->Type));
		if (CurrentElapsed < RequiredDuration)
		{
			CurrentElapsed = RequiredDuration;
		}
	}
}

TArray<FBattleEvent> FBattleEventPlayback::DrainQueued()
{
	TArray<FBattleEvent> Drained;
	if (QueueHead < Queue.Num())
	{
		Drained.Reserve(Queue.Num() - QueueHead);
		for (int32 Index = QueueHead; Index < Queue.Num(); ++Index)
		{
			Drained.Add(Queue[Index]);
		}
	}
	Queue.Reset();
	QueueHead = 0;
	FinishCurrent();
	return Drained;
}

bool FBattleEventPlayback::IsIdle() const
{
	return !CurrentEvent.IsSet() && QueueHead >= Queue.Num();
}

const FBattleEvent* FBattleEventPlayback::GetCurrent() const
{
	return CurrentEvent.IsSet() ? &CurrentEvent.GetValue() : nullptr;
}

int32 FBattleEventPlayback::NumQueued() const
{
	return Queue.Num() - QueueHead;
}

int32 FBattleEventPlayback::GetTimeoutCount() const
{
	return TimeoutCount;
}

void FBattleEventPlayback::Reset()
{
	Queue.Reset();
	QueueHead = 0;
	FinishCurrent();
	TimeoutCount = 0;
}

void FBattleEventPlayback::FinishCurrent()
{
	CurrentEvent.Reset();
	CurrentElapsed = 0.0;
	ActiveHolds.Reset();
}
