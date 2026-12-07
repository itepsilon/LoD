#include "Field/FieldThreatModel.h"

void FFieldThreatModel::Reset(float InInitialThreat, float InGraceSeconds)
{
	ThreatMeter = bHostileZone ? FMath::Clamp(InInitialThreat, 0.0f, 0.99f) : 0.0f;
	GraceRemainingSeconds = FMath::Max(0.0f, InGraceSeconds);
}

void FFieldThreatModel::SetZone(int32 InZoneIndex, bool bInHostileZone, float InTriggerDistanceCm)
{
	ActiveZoneIndex = InZoneIndex;
	bHostileZone = bInHostileZone;
	TriggerDistanceCm = bInHostileZone ? FMath::Max(1.0f, InTriggerDistanceCm) : 0.0f;
	if (!bHostileZone)
	{
		ThreatMeter = 0.0f;
	}
}

bool FFieldThreatModel::AdvanceMovement(float InHorizontalDistanceCm, float InDeltaSeconds)
{
	const float SafeDt = FMath::Max(0.0f, InDeltaSeconds);
	if (GraceRemainingSeconds > 0.0f)
	{
		GraceRemainingSeconds = FMath::Max(0.0f, GraceRemainingSeconds - SafeDt);
		return false;
	}
	if (!bHostileZone || TriggerDistanceCm <= 0.0f || InHorizontalDistanceCm <= 0.0f)
	{
		return false;
	}

	ThreatMeter = FMath::Clamp(ThreatMeter + (InHorizontalDistanceCm / TriggerDistanceCm), 0.0f, 1.0f);
	return ThreatMeter >= 1.0f;
}

EFieldThreatTier FFieldThreatModel::GetTier() const
{
	if (!bHostileZone)
	{
		return EFieldThreatTier::Safe;
	}
	if (ThreatMeter >= ImminentThreshold)
	{
		return EFieldThreatTier::Imminent;
	}
	if (ThreatMeter >= RisingThreshold)
	{
		return EFieldThreatTier::Rising;
	}
	return EFieldThreatTier::Low;
}
