#pragma once

#include "CoreMinimal.h"

enum class EBattleElement : uint8
{
	None,
	Ember,
	Gale,
	Stone,
	Astral,
	Eclipse
};

enum class EAffinityResult : uint8
{
	Neutral,
	Weak,
	Resist
};

enum class EBattleStatus : uint8
{
	None,
	Burn,
	Barrier,
	Sunder,
	Haste
};

struct FActiveStatus
{
	EBattleStatus Type = EBattleStatus::None;
	int32 TurnsRemaining = 0;
	bool bSkipNextEndTick = false;
};

struct BATTLECORE_API FBattleElements
{
	static EAffinityResult EvaluateAffinity(EBattleElement AttackElem, EBattleElement DefenderElem);
	static float AffinityMultiplier(EAffinityResult Result);
};
