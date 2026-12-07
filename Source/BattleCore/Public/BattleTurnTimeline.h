#pragma once

#include "CoreMinimal.h"

/**
 * Initiative timeline. Every tick each living combatant gains Speed initiative; a combatant at or above
 * the threshold may act, then loses the threshold. When several are ready: highest initiative, then
 * higher Speed, then party before enemies, then lower slot index.
 */
class BATTLECORE_API FBattleTurnTimeline
{
public:
	void Reset();
	int32 AddCombatant(int32 Speed, bool bIsParty);
	void SetAlive(int32 Index, bool bAlive);
	void SetSpeed(int32 Index, int32 NewSpeed);
	int32 AdvanceToNextTurn();
	TArray<int32> Preview(int32 Count) const;

private:
	struct FEntry
	{
		int32 Speed = 1;
		int32 Initiative = 0;
		bool bIsParty = true;
		bool bAlive = true;
	};

	int32 PickReady() const;
	static bool IsHigherPriority(const FEntry& Candidate, const FEntry& Current);

	TArray<FEntry> Entries;
};
