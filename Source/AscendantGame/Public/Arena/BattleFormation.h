#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

struct ASCENDANTGAME_API FBattleFormation
{
	static constexpr double SideOffset = 450.0;   // cm from arena center along X
	static constexpr double SlotSpacing = 260.0;  // cm between slots along Y

	/** Party on -X facing +X, enemies on +X facing -X, slots centered on Y. Relative to ArenaOrigin. */
	static FTransform SlotTransform(EBattleSide Side, int32 SlotIndex, int32 SlotCount, const FTransform& ArenaOrigin);

	/** Where an attacker stands to strike: Distance cm in front of the target, toward the attacker. */
	static FVector StrikePosition(const FVector& AttackerHome, const FVector& TargetLocation, double Distance = 160.0);
};

namespace BattleMotion
{
	/** 0->1->0 over Duration (smoothstep out and back); 0 outside [0, Duration]. */
	ASCENDANTGAME_API float LungeAlpha(float Time, float Duration);

	/** Decaying shake in [-1, 1] that reaches 0 at Duration. */
	ASCENDANTGAME_API float FlinchOffset(float Time, float Duration);

	ASCENDANTGAME_API float EaseInOut(float Alpha);
}
