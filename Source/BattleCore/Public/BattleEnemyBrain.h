#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "BattleTypes.h"

enum class EEnemyAction : uint8
{
	BasicAttack,
	StrongAttack,
	Buff
};

struct BATTLECORE_API FBattleEnemyBrain
{
	static EEnemyAction ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream);
	static int32 ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream& Stream);
	static float MoveMultiplier(EEnemyAction Action);
	static bool RollCounter(const FEnemyBehavior& Behavior, FRandomStream& Stream);
	static int32 ChooseCounterBeat(int32 NumBeats, FRandomStream& Stream);
};
