#pragma once

#include "CoreMinimal.h"
#include "Misc/Optional.h"
#include "Templates/Function.h"
#include "BattleEvents.h"
#include "Battle/BattleEventPacing.h"

/** Presents queued events one at a time. An event finishes when its min duration elapsed and all holds are released, or when SafetyTimeout passes (logged, counted). */
class ASCENDANTGAME_API FBattleEventPlayback
{
public:
	explicit FBattleEventPlayback(const FBattleEventPacing& InPacing = FBattleEventPacing());

	void SetPacing(const FBattleEventPacing& InPacing);
	const FBattleEventPacing& GetPacing() const;

	void Enqueue(const TArray<FBattleEvent>& Events);

	/** Advances the current event; starts following events (calling Present synchronously so presenters may AcquireHold) until one is still running or the queue is empty. Zero-duration events with no holds finish in the same call. */
	void Tick(double DeltaSeconds, TFunctionRef<void(const FBattleEvent&)> Present);

	/** Holds the current event. Returns INDEX_NONE when nothing is playing. */
	int32 AcquireHold();
	void ReleaseHold(int32 HoldId);      // unknown/stale ids are ignored
	/** Satisfies the remaining minimum duration for the current event if it matches ExpectedType. */
	void SkipCurrentMinDuration(EBattleEventType ExpectedType);

	/** Removes and returns every queued (not yet started) event and finishes the current one. */
	TArray<FBattleEvent> DrainQueued();

	bool IsIdle() const;                 // nothing playing and queue empty
	const FBattleEvent* GetCurrent() const;
	int32 NumQueued() const;
	int32 GetTimeoutCount() const;
	void Reset();

private:
	void FinishCurrent();

	FBattleEventPacing Pacing;
	TArray<FBattleEvent> Queue;
	int32 QueueHead = 0;
	TOptional<FBattleEvent> CurrentEvent;
	double CurrentElapsed = 0.0;
	TSet<int32> ActiveHolds;
	int32 NextHoldId = 1;
	int32 TimeoutCount = 0;
};
