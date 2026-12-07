#include "BattleTurnTimeline.h"
#include "BattleTypes.h"

void FBattleTurnTimeline::Reset()
{
	Entries.Reset();
}

int32 FBattleTurnTimeline::AddCombatant(int32 Speed, bool bIsParty)
{
	FEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Speed = FMath::Max(1, Speed);
	Entry.bIsParty = bIsParty;
	return Entries.Num() - 1;
}

void FBattleTurnTimeline::SetAlive(int32 Index, bool bAlive)
{
	if (Entries.IsValidIndex(Index))
	{
		Entries[Index].bAlive = bAlive;
		if (!bAlive)
		{
			Entries[Index].Initiative = 0;
		}
	}
}

void FBattleTurnTimeline::SetSpeed(int32 Index, int32 NewSpeed)
{
	if (Entries.IsValidIndex(Index))
	{
		Entries[Index].Speed = FMath::Max(1, NewSpeed);
	}
}

int32 FBattleTurnTimeline::AdvanceToNextTurn()
{
	const bool bAnyAlive = Entries.ContainsByPredicate([](const FEntry& Candidate) { return Candidate.bAlive; });
	if (!bAnyAlive)
	{
		return INDEX_NONE;
	}

	int32 Ready = PickReady();
	while (Ready == INDEX_NONE)
	{
		for (FEntry& Entry : Entries)
		{
			if (Entry.bAlive)
			{
				Entry.Initiative += Entry.Speed;
			}
		}
		Ready = PickReady();
	}

	Entries[Ready].Initiative -= BattleRules::InitiativeThreshold;
	return Ready;
}

TArray<int32> FBattleTurnTimeline::Preview(int32 Count) const
{
	if (Count <= 0)
	{
		return {};
	}
	FBattleTurnTimeline Copy = *this;
	TArray<int32> Order;
	Order.Reserve(Count);
	for (int32 Turn = 0; Turn < Count; ++Turn)
	{
		const int32 Next = Copy.AdvanceToNextTurn();
		if (Next == INDEX_NONE)
		{
			break;
		}
		Order.Add(Next);
	}
	return Order;
}

int32 FBattleTurnTimeline::PickReady() const
{
	int32 Best = INDEX_NONE;
	for (int32 Index = 0; Index < Entries.Num(); ++Index)
	{
		const FEntry& Candidate = Entries[Index];
		if (!Candidate.bAlive || Candidate.Initiative < BattleRules::InitiativeThreshold)
		{
			continue;
		}
		if (Best == INDEX_NONE || IsHigherPriority(Candidate, Entries[Best]))
		{
			Best = Index;
		}
	}
	return Best;
}

bool FBattleTurnTimeline::IsHigherPriority(const FEntry& Candidate, const FEntry& Current)
{
	if (Candidate.Initiative != Current.Initiative)
	{
		return Candidate.Initiative > Current.Initiative;
	}
	if (Candidate.Speed != Current.Speed)
	{
		return Candidate.Speed > Current.Speed;
	}
	if (Candidate.bIsParty != Current.bIsParty)
	{
		return Candidate.bIsParty;
	}
	return false; // equal: the earlier (lower) slot index keeps priority
}
