#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"
#include "BattleTypes.h"

enum class EEnemyAction : uint8
{
	BasicAttack,
	StrongAttack,
	Buff,
	JudgmentWindup
};

struct BATTLECORE_API FBattleEnemyBrain
{
	static EEnemyAction ChooseAction(const FEnemyBehavior& Behavior, FRandomStream& Stream, float JudgmentWeight = 0.0f);
	static int32 ChooseTarget(const TArray<int32>& LivingPartyIndices, FRandomStream& Stream);
	static float MoveMultiplier(EEnemyAction Action);
	static bool RollCounter(const FEnemyBehavior& Behavior, FRandomStream& Stream);
	static int32 ChooseCounterBeat(int32 NumBeats, FRandomStream& Stream);
};
