#include "BattleEnemyBrain.h"

EEnemyAction FBattleEnemyBrain::ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream)
{
	const float Total = Behavior.BasicWeight + Behavior.StrongWeight + Behavior.BuffWeight;
	const float Roll = Stream.GetFraction() * Total;
	if (Roll < Behavior.BasicWeight)
	{
		return EEnemyAction::BasicAttack;
	}
	if (Roll < Behavior.BasicWeight + Behavior.StrongWeight)
	{
		return EEnemyAction::StrongAttack;
	}
	return EEnemyAction::Buff;
}

int32 FBattleEnemyBrain::ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream& Stream)
{
	if (LivingPartyIndices.IsEmpty())
	{
		return INDEX_NONE;
	}
	return LivingPartyIndices[Stream.RandRange(0, LivingPartyIndices.Num() - 1)];
}

float FBattleEnemyBrain::MoveMultiplier(EEnemyAction Action)
{
	switch (Action)
	{
	case EEnemyAction::BasicAttack:
		return BattleRules::EnemyBasicMultiplier;
	case EEnemyAction::StrongAttack:
		return BattleRules::EnemyStrongMultiplier;
	default:
		return 0.0f;
	}
}

bool FBattleEnemyBrain::RollCounter(const FEnemyBehavior& Behavior, FRandomStream& Stream)
{
	return Behavior.CounterChance > 0.0f && Stream.GetFraction() < Behavior.CounterChance;
}

int32 FBattleEnemyBrain::ChooseCounterBeat(int32 NumBeats, FRandomStream& Stream)
{
	if (NumBeats < 2)
	{
		return INDEX_NONE;
	}
	return Stream.RandRange(1, NumBeats - 1);
}
