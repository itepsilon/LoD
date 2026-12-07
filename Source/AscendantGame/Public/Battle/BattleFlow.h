#pragma once

#include "CoreMinimal.h"
#include "BattleSimulation.h"
#include "Battle/BattleEventPacing.h"
#include "Battle/BattleEventPlayback.h"
#include "Battle/BattleStrikeClock.h"

enum class EBattleFlowState : uint8
{
	Idle,
	Presenting,
	AwaitingCommand,
	Striking,
	Finished
};

enum class EBattleCommand : uint8
{
	Attack,
	Defend,
	Item,
	Ascend,
	Magic
};

class ASCENDANTGAME_API FBattleFlow
{
public:
	DECLARE_MULTICAST_DELEGATE_TwoParams(FOnEvent, const FBattleEvent& /*Event*/, bool /*bLive*/);
	DECLARE_MULTICAST_DELEGATE_OneParam(FOnStateChanged, EBattleFlowState);
	FOnEvent OnEvent;
	FOnStateChanged OnStateChanged;

	explicit FBattleFlow(const FBattleEventPacing& InPacing = FBattleEventPacing());
	void SetPacing(const FBattleEventPacing& InPacing);

	/** Starts (or restarts) the battle. On failure state stays/returns to Idle. */
	ECommandResult Begin(const FBattleSetup& InSetup, TArray<FString>* OutErrors = nullptr);

	/** DeltaSeconds paces presentation; NowSeconds is the real-time strike clock source. */
	void Tick(double DeltaSeconds, double NowSeconds);

	/** Only in AwaitingCommand (else WrongPhase). Attack needs a living enemy TargetIndex. */
	ECommandResult SubmitCommand(EBattleCommand Command, int32 TargetIndex = INDEX_NONE);

	/** Only in AwaitingCommand (else WrongPhase). Uses a pouch item slot on an optional ally TargetIndex. */
	ECommandResult SubmitItemCommand(int32 InSlotIndex, int32 InTargetIndex = INDEX_NONE);

	/** Only in AwaitingCommand (else WrongPhase). Casts an Ascended spell on an optional TargetIndex. */
	ECommandResult SubmitSpellCommand(int32 InSpellIndex, int32 InTargetIndex = INDEX_NONE);

	/** Ignored unless Striking. PressSeconds uses the same clock as Tick's NowSeconds. */
	void StrikePressed(double PressSeconds);

	ECommandResult UpdateAccessibility(double InputLatencyOffset, bool bTimingAssist, bool bAutoStrike);

	int32 AcquireHold();
	void ReleaseHold(int32 HoldId);
	void SkipCurrentEventDuration(EBattleEventType ExpectedType);

	EBattleFlowState GetState() const;
	const FBattleSimulation& GetSimulation() const;
	/** Strike display time (seconds since the strike presentation began); 0 unless Striking. */
	double GetStrikeElapsed(double NowSeconds) const;
	int32 GetPlaybackTimeoutCount() const;

private:
	void SetState(EBattleFlowState NewState);
	void ProcessStrikeEvents(TArray<FBattleEvent>&& Events);

	FBattleSimulation Simulation;
	FBattleEventPlayback Playback;
	FBattleStrikeClock StrikeClock;
	EBattleFlowState State = EBattleFlowState::Idle;
};
