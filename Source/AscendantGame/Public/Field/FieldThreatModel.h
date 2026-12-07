#pragma once

#include "CoreMinimal.h"

enum class EFieldThreatTier : uint8
{
	Safe,
	Low,
	Rising,
	Imminent
};

/**
 * Pure-C++ (UObject-free) Threat Sigil state machine driven by horizontal walking distance in hostile zones.
 */
class ASCENDANTGAME_API FFieldThreatModel
{
public:
	static constexpr float RisingThreshold = 0.45f;
	static constexpr float ImminentThreshold = 0.80f;
	static constexpr float DefaultPostBattleGraceSeconds = 2.5f;

	void Reset(float InInitialThreat = 0.0f, float InGraceSeconds = 0.0f);
	void SetZone(int32 InZoneIndex, bool bInHostileZone, float InTriggerDistanceCm);

	/**
	 * Advances grace timer and adds distance-based Threat when inside a hostile zone after grace expires.
	 * Returns true on the step that Threat reaches 1.0 (roaming encounter trigger).
	 */
	bool AdvanceMovement(float InHorizontalDistanceCm, float InDeltaSeconds);

	float GetThreatMeter() const { return ThreatMeter; }
	float GetGraceRemainingSeconds() const { return GraceRemainingSeconds; }
	bool IsInGracePeriod() const { return GraceRemainingSeconds > 0.0f; }
	int32 GetActiveZoneIndex() const { return ActiveZoneIndex; }
	bool IsInHostileZone() const { return bHostileZone; }
	EFieldThreatTier GetTier() const;

private:
	float ThreatMeter = 0.0f;
	float GraceRemainingSeconds = 0.0f;
	int32 ActiveZoneIndex = INDEX_NONE;
	bool bHostileZone = false;
	float TriggerDistanceCm = 0.0f;
};
