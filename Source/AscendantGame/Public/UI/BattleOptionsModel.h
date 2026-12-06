#pragma once

#include "CoreMinimal.h"

enum class EBattleOptionRow : uint8
{
	TimingAssist,
	AutoStrike,
	LatencyOffset,
	Calibrate,
	Close
};

enum class EBattleOptionsAction : uint8
{
	None,
	OpenCalibration,
	Close
};

class ASCENDANTGAME_API FBattleOptionsModel
{
public:
	static constexpr float LatencyStepMs = 5.0f;

	void Open(float InLatencyOffsetMs, bool bInTimingAssist, bool bInAutoStrike);
	void MoveSelection(int32 Delta);
	void Adjust(int32 Direction);
	EBattleOptionsAction Confirm();
	void SetLatencyOffsetMs(float Milliseconds);

	EBattleOptionRow GetSelectedRow() const;
	int32 GetSelectedIndex() const { return SelectedIndex; }
	float GetLatencyOffsetMs() const { return LatencyOffsetMs; }
	bool IsTimingAssistEnabled() const { return bTimingAssist; }
	bool IsAutoStrikeEnabled() const { return bAutoStrike; }
	bool IsDirty() const;

private:
	static constexpr int32 NumRows = 5;
	static float SanitizeLatencyMs(float Milliseconds);

	int32 SelectedIndex = 0;
	float LatencyOffsetMs = 0.0f;
	bool bTimingAssist = false;
	bool bAutoStrike = false;

	float InitialLatencyOffsetMs = 0.0f;
	bool bInitialTimingAssist = false;
	bool bInitialAutoStrike = false;
};
